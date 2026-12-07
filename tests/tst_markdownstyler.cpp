// M3 MarkdownStyler：setMarkdown() 之後的 GitHub 風格外觀調整
#include "testutil.h"
#include "markdownstyler.h"

#include <QFontDatabase>
#include <QPalette>
#include <QRegularExpression>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextTable>

namespace {

constexpr int kQuoteBoxProperty = QTextFormat::UserProperty + 1; // 與 markdownstyler.cpp 相同

QPalette lightPalette()
{
    QPalette p;
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::Text, Qt::black);
    return p;
}

QPalette darkPalette()
{
    QPalette p;
    p.setColor(QPalette::Base, QColor(30, 30, 30));
    p.setColor(QPalette::Text, QColor(230, 230, 230));
    return p;
}

std::unique_ptr<QTextDocument> styled(const QString &md, const QPalette &pal = lightPalette())
{
    auto doc = std::make_unique<QTextDocument>();
    doc->setMarkdown(md, QTextDocument::MarkdownDialectGitHub);
    MarkdownStyler::apply(doc.get(), pal, QFontDatabase::systemFont(QFontDatabase::FixedFont));
    return doc;
}

QList<QTextFrame *> allFrames(QTextFrame *root)
{
    QList<QTextFrame *> out;
    for (QTextFrame *child : root->childFrames()) {
        out.append(child);
        out += allFrames(child);
    }
    return out;
}

QTextBlock findBlock(QTextDocument *doc, const QString &text)
{
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
        if (b.text().contains(text))
            return b;
    return {};
}

QStringList nonEmptyLines(const QString &s)
{
    QStringList out;
    for (const QString &l : s.split(QRegularExpression(QStringLiteral("[\\n\\x{2029}\\x{2028}]"))))
        if (!l.trimmed().isEmpty())
            out.append(l.trimmed());
    return out;
}

} // namespace

class TestMarkdownStyler : public QObject
{
    Q_OBJECT

private slots:
    void textIsPreserved();
    void codeBlockIsFramed();
    void inlineCodeHasBackground();
    void tableHasBordersAndBoldHeader();
    void quoteBecomesSideBarBox();
    void headingRules();
    void lineHeights();
    void darkPaletteUsesDarkBackground();
};

// 套樣式只能改外觀，不能弄丟任何文字
void TestMarkdownStyler::textIsPreserved()
{
    const QString md = QStringLiteral(
        "# H1\n\n段落 **粗** `code`\n\n> 引用一\n> 引用二\n\n```cpp\nint a = 1;\nint b = 2;\n```\n\n"
        "| A | B |\n|---|---|\n| 1 | 2 |\n\n- 清單\n- 項目\n\n結尾\n");
    QTextDocument plainDoc;
    plainDoc.setMarkdown(md, QTextDocument::MarkdownDialectGitHub);
    auto doc = styled(md);
    QCOMPARE(nonEmptyLines(doc->toPlainText()), nonEmptyLines(plainDoc.toPlainText()));
}

void TestMarkdownStyler::codeBlockIsFramed()
{
    auto doc = styled(QStringLiteral("前\n\n```cpp\nint a = 1;\nint b = 2;\n```\n\n後\n"));
    QTextFrame *codeFrame = nullptr;
    for (QTextFrame *f : allFrames(doc->rootFrame()))
        if (!qobject_cast<QTextTable *>(f))
            codeFrame = f;
    QVERIFY(codeFrame);
    const QTextFrameFormat ff = codeFrame->frameFormat();
    QCOMPARE(ff.border(), 1.0);
    QCOMPARE(ff.padding(), 10.0);
    QVERIFY(ff.background().style() != Qt::NoBrush);

    // insertFrame 會讓框內第一行遺失程式碼格式（踩過的坑），必須補回
    const QTextBlock first = codeFrame->firstCursorPosition().block();
    QVERIFY(first.text().contains(QStringLiteral("int a")));
    QVERIFY(first.blockFormat().hasProperty(QTextFormat::BlockCodeFence)
            || first.blockFormat().hasProperty(QTextFormat::BlockCodeLanguage));
    // 程式碼長行要能換行，避免整份文件出現水平捲軸
    QVERIFY(!first.blockFormat().nonBreakableLines());
}

void TestMarkdownStyler::inlineCodeHasBackground()
{
    auto doc = styled(QStringLiteral("一般文字 `inline` 一般文字\n"));
    const QTextBlock b = findBlock(doc.get(), QStringLiteral("inline"));
    QVERIFY(b.isValid());
    bool found = false;
    for (auto it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (f.text() == QStringLiteral("inline")) {
            found = true;
            QVERIFY(f.charFormat().fontFixedPitch());
            QVERIFY(f.charFormat().background().style() != Qt::NoBrush);
            QVERIFY(!f.charFormat().hasProperty(QTextFormat::FontPointSize)); // 才會跟著縮放
        }
    }
    QVERIFY(found);
}

void TestMarkdownStyler::tableHasBordersAndBoldHeader()
{
    auto doc = styled(QStringLiteral("| 項目 | 數量 |\n|:---|---:|\n| 甲 | 1 |\n| 乙 | 2 |\n"));
    QTextTable *table = nullptr;
    for (QTextFrame *f : allFrames(doc->rootFrame()))
        if (auto *t = qobject_cast<QTextTable *>(f))
            table = t;
    QVERIFY(table);
    QCOMPARE(table->rows(), 3);
    QCOMPARE(table->format().border(), 1.0);
    QCOMPARE(table->format().cellPadding(), 6.0);
    QVERIFY(!table->format().hasProperty(kQuoteBoxProperty));

    const QTextTableCell header = table->cellAt(0, 0);
    QVERIFY(header.format().background().style() != Qt::NoBrush);
    QCOMPARE(header.firstCursorPosition().charFormat().fontWeight(), int(QFont::Bold));
    // 表頭沿用資料列的對齊（第 2 欄 ---: 靠右）
    QVERIFY(table->cellAt(0, 1).firstCursorPosition().blockFormat().alignment() & Qt::AlignRight);
}

void TestMarkdownStyler::quoteBecomesSideBarBox()
{
    auto doc = styled(QStringLiteral("前\n\n> 引用文字\n\n後\n"));
    QTextTable *box = nullptr;
    for (QTextFrame *f : allFrames(doc->rootFrame()))
        if (auto *t = qobject_cast<QTextTable *>(f); t && t->format().hasProperty(kQuoteBoxProperty))
            box = t;
    QVERIFY(box);
    QCOMPARE(box->format().border(), 0.0);
    const QTextTableCellFormat cf = box->cellAt(0, 0).format().toTableCellFormat();
    QCOMPARE(cf.leftBorder(), 4.0);
    QVERIFY(box->cellAt(0, 0).firstCursorPosition().block().text().contains(QStringLiteral("引用文字")));

    const QTextBlock quote = findBlock(doc.get(), QStringLiteral("引用文字"));
    const QTextBlock normal = findBlock(doc.get(), QStringLiteral("後"));
    QVERIFY(quote.begin().fragment().charFormat().foreground().color()
            != normal.begin().fragment().charFormat().foreground().color());
}

void TestMarkdownStyler::headingRules()
{
    auto doc = styled(QStringLiteral("# 一\n\n## 二\n\n### 三\n"));
    const auto rule = QTextFormat::BlockTrailingHorizontalRulerWidth;
    QVERIFY(findBlock(doc.get(), QStringLiteral("一")).blockFormat().hasProperty(rule));
    QVERIFY(findBlock(doc.get(), QStringLiteral("二")).blockFormat().hasProperty(rule));
    QVERIFY(!findBlock(doc.get(), QStringLiteral("三")).blockFormat().hasProperty(rule));
}

void TestMarkdownStyler::lineHeights()
{
    auto doc = styled(QStringLiteral("段落文字\n\n- 清單項目\n"));
    const QTextBlockFormat p = findBlock(doc.get(), QStringLiteral("段落文字")).blockFormat();
    QCOMPARE(p.lineHeightType(), int(QTextBlockFormat::ProportionalHeight));
    QCOMPARE(p.lineHeight(), 150.0);
    const QTextBlockFormat li = findBlock(doc.get(), QStringLiteral("清單項目")).blockFormat();
    QCOMPARE(li.lineHeight(), 135.0);
}

void TestMarkdownStyler::darkPaletteUsesDarkBackground()
{
    auto doc = styled(QStringLiteral("```\ncode\n```\n"), darkPalette());
    QTextFrame *codeFrame = nullptr;
    for (QTextFrame *f : allFrames(doc->rootFrame()))
        if (!qobject_cast<QTextTable *>(f))
            codeFrame = f;
    QVERIFY(codeFrame);
    QVERIFY(codeFrame->frameFormat().background().color().lightness() < 100);
}

QTEST_MAIN(TestMarkdownStyler)
#include "tst_markdownstyler.moc"
