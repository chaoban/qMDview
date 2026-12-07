// M4 MarkdownHighlighter：編輯器的語法上色
#include "testutil.h"
#include "markdownhighlighter.h"

#include <QPalette>
#include <QPlainTextEdit>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

namespace {

// 取得某一行第 pos 個字元的上色格式（QSyntaxHighlighter 寫在 layout 的 formats 裡）
QTextCharFormat formatAt(const QTextBlock &block, int pos)
{
    const auto formats = block.layout()->formats();
    QTextCharFormat result;
    for (const QTextLayout::FormatRange &r : formats)
        if (pos >= r.start && pos < r.start + r.length)
            result = r.format;
    return result;
}

} // namespace

class TestMarkdownHighlighter : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void headingIsBold();
    void boldItalicStrike();
    void inlineCodeWinsOverItalic();
    void fencedCodeSpansLines();
    void tildeFenceNotClosedByBacktick();
    void listMarkerAndLink();
    void horizontalRule();
    void editingReclosesFence();
    void darkPaletteChangesColors();

private:
    QTextBlock line(int n) const { return m_doc->findBlockByNumber(n); }
    void setText(const QString &t)
    {
        m_editor->setPlainText(t);
        QCoreApplication::processEvents();
    }

    // 與 DocumentTab 相同：上色器掛在 QPlainTextEdit 的文件上
    std::unique_ptr<QPlainTextEdit> m_editor;
    QTextDocument *m_doc = nullptr;
    MarkdownHighlighter *m_hl = nullptr;
};

void TestMarkdownHighlighter::init()
{
    m_editor = std::make_unique<QPlainTextEdit>();
    m_doc = m_editor->document();
    m_hl = new MarkdownHighlighter(m_doc);
    QPalette light;
    light.setColor(QPalette::Base, Qt::white);
    m_hl->updateColors(light);
}

void TestMarkdownHighlighter::headingIsBold()
{
    setText(QStringLiteral("# 標題\n一般"));
    QCOMPARE(formatAt(line(0), 2).fontWeight(), int(QFont::Bold));
    QVERIFY(formatAt(line(1), 0).fontWeight() != int(QFont::Bold));
}

void TestMarkdownHighlighter::boldItalicStrike()
{
    setText(QStringLiteral("a **粗體** b *斜體* c ~~刪除~~"));
    const QTextBlock b = line(0);
    QCOMPARE(formatAt(b, b.text().indexOf(QStringLiteral("粗"))).fontWeight(), int(QFont::Bold));
    QVERIFY(formatAt(b, b.text().indexOf(QStringLiteral("斜"))).fontItalic());
    QVERIFY(formatAt(b, b.text().indexOf(QStringLiteral("刪"))).fontStrikeOut());
}

void TestMarkdownHighlighter::inlineCodeWinsOverItalic()
{
    setText(QStringLiteral("`a*b*c` 之後"));
    const QTextCharFormat code = formatAt(line(0), 1);
    const QTextCharFormat after = formatAt(line(0), 8);
    QVERIFY(code.foreground().style() != Qt::NoBrush);
    QVERIFY(code.foreground() != after.foreground());
}

void TestMarkdownHighlighter::fencedCodeSpansLines()
{
    setText(QStringLiteral("```\n# 不是標題\n**不是粗體**\n```\n# 標題"));
    const QColor codeBg = formatAt(line(1), 0).background().color();
    QVERIFY(formatAt(line(1), 0).background().style() != Qt::NoBrush);
    QVERIFY(formatAt(line(1), 2).fontWeight() != int(QFont::Bold)); // 區塊內不套 Markdown 規則
    QCOMPARE(formatAt(line(2), 0).background().color(), codeBg);
    QCOMPARE(formatAt(line(4), 2).fontWeight(), int(QFont::Bold));  // 圍欄結束後恢復
}

void TestMarkdownHighlighter::tildeFenceNotClosedByBacktick()
{
    setText(QStringLiteral("~~~\n```\n還在區塊內\n~~~\n# 標題"));
    QVERIFY(formatAt(line(2), 0).background().style() != Qt::NoBrush);
    QCOMPARE(formatAt(line(4), 2).fontWeight(), int(QFont::Bold));
}

void TestMarkdownHighlighter::listMarkerAndLink()
{
    setText(QStringLiteral("- [ ] 待辦 [連結](http://x.y)"));
    const QTextBlock b = line(0);
    QCOMPARE(formatAt(b, 0).fontWeight(), int(QFont::Bold));                  // 清單符號
    const int link = b.text().indexOf(QStringLiteral("[連結]"));
    QVERIFY(formatAt(b, link).foreground().style() != Qt::NoBrush);
    QVERIFY(formatAt(b, link).foreground() != formatAt(b, b.text().indexOf(QStringLiteral("待"))).foreground());
}

void TestMarkdownHighlighter::horizontalRule()
{
    setText(QStringLiteral("文字\n\n- - -\n"));
    QVERIFY(formatAt(line(2), 0).foreground().style() != Qt::NoBrush);
}

void TestMarkdownHighlighter::editingReclosesFence()
{
    setText(QStringLiteral("```\ncode\n```\n# 標題"));
    QCOMPARE(formatAt(line(3), 2).fontWeight(), int(QFont::Bold));
    // 刪掉結束圍欄：後面的標題要變成程式碼（區塊狀態會往下傳遞）
    QTextCursor c(line(2));
    c.select(QTextCursor::BlockUnderCursor);
    c.removeSelectedText();
    QVERIFY(formatAt(m_doc->findBlockByNumber(2), 0).background().style() != Qt::NoBrush);
}

void TestMarkdownHighlighter::darkPaletteChangesColors()
{
    setText(QStringLiteral("# 標題"));
    const QColor light = formatAt(line(0), 2).foreground().color();
    QPalette dark;
    dark.setColor(QPalette::Base, QColor(20, 20, 20));
    m_hl->updateColors(dark);
    QVERIFY(formatAt(line(0), 2).foreground().color() != light);
}

QTEST_MAIN(TestMarkdownHighlighter)
#include "tst_markdownhighlighter.moc"
