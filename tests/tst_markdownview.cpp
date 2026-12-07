// M2 MarkdownView：Markdown 渲染、HTML 空元素前處理、front matter、標題／錨點、
//    捲動定位、連結、相對路徑圖片、縮放
#include "testutil.h"
#include "markdownview.h"

#include <QElapsedTimer>
#include <QImage>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>

class TestMarkdownView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    // 渲染與前處理
    void rendersBasicMarkdown();
    void frontMatterIsHidden();
    void horizontalRuleAtTopIsNotFrontMatter();
    void voidHtmlTagsKeepFollowingText_data();
    void voidHtmlTagsKeepFollowingText();
    void voidHtmlTagsFixtureDocument();
    void codeKeepsLiteralTags_data();
    void codeKeepsLiteralTags();

    // 標題、錨點、原始碼行號
    void headingsAndAnchors();
    void makeAnchor_data();
    void makeAnchor();
    void headingSourceLines_data();
    void headingSourceLines();
    void headingSourceLinesMatchRenderedHeadings_data();
    void headingSourceLinesMatchRenderedHeadings();
    void headingsInsideContainers_data();
    void headingsInsideContainers();

    // 捲動
    void scrollToFragment();
    void currentHeadingFollowsScroll();
    void keepScrollOnRerender();
    void scrollRatioRoundTrip();

    // 連結、圖片、縮放、主題
    void relativeMarkdownLinkEmitsSignal();
    void fragmentLinkScrollsWithoutSignal();
    void relativeImageIsLoaded();
    void remoteImageIsNotDownloaded();
    void zoomIsClamped();
    void paletteChangeRebuilds();

    // 效能（寬鬆上限，用來抓「突然慢 10 倍」這類退化）
    void largeDocumentRendersInTime();

private:
    MarkdownView *makeView(const QString &md, const QString &baseDir = QString());
    QString plain(MarkdownView *v) const { return v->document()->toPlainText(); }
    QString longDocument(int sections) const;

    QTemporaryDir m_dir;
    std::unique_ptr<MarkdownView> m_view;
};

void TestMarkdownView::initTestCase()
{
    QVERIFY(m_dir.isValid());
}

MarkdownView *TestMarkdownView::makeView(const QString &md, const QString &baseDir)
{
    m_view = std::make_unique<MarkdownView>();
    m_view->resize(700, 500);
    m_view->show();
    if (!QTest::qWaitForWindowExposed(m_view.get()))
        qWarning("window not exposed");
    m_view->renderMarkdown(md, baseDir, false);
    return m_view.get();
}

QString TestMarkdownView::longDocument(int sections) const
{
    QString md;
    for (int i = 1; i <= sections; ++i) {
        md += QStringLiteral("## Section %1\n\n").arg(i);
        for (int p = 0; p < 4; ++p)
            md += QStringLiteral("段落文字 paragraph text %1-%2，用來撐出足夠的高度。\n\n").arg(i).arg(p);
    }
    return md;
}

// ---------------------------------------------------------------------------

void TestMarkdownView::rendersBasicMarkdown()
{
    MarkdownView *v = makeView(QStringLiteral("# 標題\n\n**粗體** 與 `code`\n\n- a\n- b\n"));
    const QString text = plain(v);
    QVERIFY(text.contains(QStringLiteral("標題")));
    QVERIFY(text.contains(QStringLiteral("粗體")));
    QVERIFY(!text.contains(QStringLiteral("**")));
    QCOMPARE(v->headings().size(), 1);
    QCOMPARE(v->markdown(), QStringLiteral("# 標題\n\n**粗體** 與 `code`\n\n- a\n- b\n"));
}

void TestMarkdownView::frontMatterIsHidden()
{
    MarkdownView *v = makeView(QStringLiteral("---\ntitle: 測試\nauthor: SAD\n---\n\n# 內文標題\n\n內容\n"));
    QVERIFY(!plain(v).contains(QStringLiteral("title")));
    QVERIFY(!plain(v).contains(QStringLiteral("author")));
    QVERIFY(plain(v).contains(QStringLiteral("內容")));
    QCOMPARE(v->headings().size(), 1);
    QCOMPARE(v->headings().first().text, QStringLiteral("內文標題"));
}

void TestMarkdownView::horizontalRuleAtTopIsNotFrontMatter()
{
    // 開頭的 --- 後面不是 key: value，是水平線，不能把後面內容當 front matter 吃掉
    MarkdownView *v = makeView(QStringLiteral("---\n\n# 標題\n\n內容\n\n---\n\n結尾\n"));
    QVERIFY(plain(v).contains(QStringLiteral("內容")));
    QVERIFY(plain(v).contains(QStringLiteral("結尾")));
    QCOMPARE(v->headings().size(), 1);
}

// 1.3.1 修正：<br>、<hr>、<img> 不寫斜線時，Qt 會吞掉之後所有文字
void TestMarkdownView::voidHtmlTagsKeepFollowingText_data()
{
    QTest::addColumn<QString>("md");
    QTest::addColumn<QStringList>("mustContain");
    QTest::addColumn<bool>("literalBrAllowed"); // 跳脫的 \<br> 本來就該顯示成文字

    QTest::newRow("table-br")
        << QStringLiteral("| A | B |\n|---|---|\n| 一<br>二 | x |\n\n表格之後 AFTER\n")
        << QStringList{ QStringLiteral("二"), QStringLiteral("AFTER") } << false;
    QTest::newRow("paragraph-br")
        << QStringLiteral("第一行<br>第二行\n\n# 後面的標題\n")
        << QStringList{ QStringLiteral("第二行"), QStringLiteral("後面的標題") } << false;
    QTest::newRow("uppercase-and-space")
        << QStringLiteral("甲<BR>乙<br >丙\n\nAFTER\n")
        << QStringList{ QStringLiteral("乙"), QStringLiteral("丙"), QStringLiteral("AFTER") } << false;
    QTest::newRow("hr")
        << QStringLiteral("上方\n\n<hr>\n\n下方 AFTER\n")
        << QStringList{ QStringLiteral("下方 AFTER") } << false;
    QTest::newRow("img-with-gt-in-attr")
        << QStringLiteral("前文 <img src=\"not-exist.png\" alt=\"a>b\"> 後文\n\nAFTER\n")
        << QStringList{ QStringLiteral("後文"), QStringLiteral("AFTER") } << false;
    QTest::newRow("already-closed")
        << QStringLiteral("甲<br/>乙<br />丙\n\nAFTER\n")
        << QStringList{ QStringLiteral("丙"), QStringLiteral("AFTER") } << false;
    QTest::newRow("list-item")
        << QStringLiteral("- 項目一<br>第二行\n- 項目二\n\nAFTER\n")
        << QStringList{ QStringLiteral("第二行"), QStringLiteral("項目二"), QStringLiteral("AFTER") } << false;
    QTest::newRow("list-continuation")
        << QStringLiteral("- 項目\n\n    續行<br>續行第二行\n\nAFTER\n")
        << QStringList{ QStringLiteral("續行第二行"), QStringLiteral("AFTER") } << false;
    QTest::newRow("escaped")
        << QStringLiteral("跳脫 \\<br> 文字\n\nAFTER\n")
        << QStringList{ QStringLiteral("<br>"), QStringLiteral("AFTER") } << true;
}

void TestMarkdownView::voidHtmlTagsKeepFollowingText()
{
    QFETCH(QString, md);
    QFETCH(QStringList, mustContain);
    QFETCH(bool, literalBrAllowed);
    MarkdownView *v = makeView(md);
    const QString text = plain(v);
    for (const QString &s : std::as_const(mustContain))
        QVERIFY2(text.contains(s), qUtf8Printable(QStringLiteral("缺少「%1」，實際：%2").arg(s, text)));
    if (!literalBrAllowed)
        QVERIFY2(!text.contains(QStringLiteral("<br")), qUtf8Printable(text));
}

// 1.3.1 的測試文件（dist\t131\html_void_test.md）：最後一節「結尾」必須顯示
void TestMarkdownView::voidHtmlTagsFixtureDocument()
{
    const QString md = QStringLiteral(
        "# 測試\n\n"
        "| 週次 | 內容 | 狀態 |\n|---|---|:---:|\n"
        "| **W01**<br>11/23–11/29<br>11h | 第一行<br>第二行 | [ ] |\n"
        "| **W02**<br>11/30–12/06 | 單行 | [x] |\n\n"
        "## 2\n\n第一段<BR>換行後的文字<br >再換一行\n\n"
        "## 3\n\n水平線上方\n\n<hr>\n\n水平線下方\n\n"
        "## 4\n\n前文 <img src=\"not-exist.png\" alt=\"a>b\"> 後文\n\n"
        "## 6\n\n```html\n<p>第一行<br>第二行</p>\n<hr>\n```\n\n~~~\n<img src=\"x.png\">\n~~~\n\n"
        "    縮排程式碼：<br>\n\n"
        "## 7\n\n表格請用 `<br>` 換行；雙反引號 ``a `<br>` b`` 也一樣。跳脫寫法 \\<br> 會顯示成文字。\n\n"
        "## 9. 結尾\n\n看得到這一行，代表整份文件都有顯示。\n");
    MarkdownView *v = makeView(md);
    const QString text = plain(v);
    QVERIFY(text.contains(QStringLiteral("11h")));
    QVERIFY(text.contains(QStringLiteral("水平線下方")));
    QVERIFY(text.contains(QStringLiteral("看得到這一行，代表整份文件都有顯示。")));
    QCOMPARE(v->headings().size(), 7);
    QCOMPARE(v->headings().last().text, QStringLiteral("9. 結尾"));
}

void TestMarkdownView::codeKeepsLiteralTags_data()
{
    QTest::addColumn<QString>("md");
    QTest::addColumn<QString>("literal");

    QTest::newRow("backtick-fence") << QStringLiteral("```\na<br>b\n```\n\nAFTER\n") << QStringLiteral("a<br>b");
    QTest::newRow("tilde-fence")    << QStringLiteral("~~~\n<img src=\"x.png\">\n~~~\n\nAFTER\n")
                                    << QStringLiteral("<img src=\"x.png\">");
    QTest::newRow("long-fence")     << QStringLiteral("````\n```\n<hr>\n```\n````\n\nAFTER\n") << QStringLiteral("<hr>");
    QTest::newRow("indented-code")  << QStringLiteral("段落\n\n    code<br>\n\nAFTER\n") << QStringLiteral("code<br>");
    QTest::newRow("inline-code")    << QStringLiteral("用 `<br>` 換行 AFTER\n") << QStringLiteral("<br>");
    QTest::newRow("double-backtick") << QStringLiteral("``a `<br>` b`` AFTER\n") << QStringLiteral("a `<br>` b");
}

void TestMarkdownView::codeKeepsLiteralTags()
{
    QFETCH(QString, md);
    QFETCH(QString, literal);
    MarkdownView *v = makeView(md);
    const QString text = plain(v);
    QVERIFY2(text.contains(literal), qUtf8Printable(text));
    QVERIFY2(!text.contains(QStringLiteral(" />")), qUtf8Printable(text)); // 不可被補成 <br />
    QVERIFY(text.contains(QStringLiteral("AFTER")));
}

// ---------------------------------------------------------------------------

void TestMarkdownView::headingsAndAnchors()
{
    MarkdownView *v = makeView(QStringLiteral(
        "# 概述\n\n## Hello World!\n\n### 重複\n\n### 重複\n\n#### API_v2 - Notes\n"));
    const QList<MarkdownHeading> &h = v->headings();
    QCOMPARE(h.size(), 5);
    QCOMPARE(h[0].level, 1);
    QCOMPARE(h[0].anchor, QStringLiteral("概述"));
    QCOMPARE(h[1].anchor, QStringLiteral("hello-world"));
    QCOMPARE(h[2].anchor, QStringLiteral("重複"));
    QCOMPARE(h[3].anchor, QStringLiteral("重複-1"));    // GitHub：重複的錨點加 -1、-2…
    QCOMPARE(h[4].level, 4);
    QCOMPARE(h[4].anchor, QStringLiteral("api_v2---notes"));
    for (const MarkdownHeading &x : h)
        QVERIFY(x.blockNumber >= 0);
}

void TestMarkdownView::makeAnchor_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("anchor");
    QTest::newRow("ascii")       << QStringLiteral("Hello World") << QStringLiteral("hello-world");
    QTest::newRow("punctuation") << QStringLiteral("What's new? (v1.3)") << QStringLiteral("whats-new-v13");
    QTest::newRow("cjk")         << QStringLiteral("第二節") << QStringLiteral("第二節");
    QTest::newRow("cjk-space")   << QStringLiteral("中文 標題") << QStringLiteral("中文-標題");
    QTest::newRow("trim")        << QStringLiteral("  Trim Me  ") << QStringLiteral("trim-me");
    QTest::newRow("fullwidth-punct") << QStringLiteral("跳到「表格」") << QStringLiteral("跳到表格");
}

void TestMarkdownView::makeAnchor()
{
    QFETCH(QString, text);
    QFETCH(QString, anchor);
    QCOMPARE(MarkdownView::makeAnchor(text), anchor);
}

void TestMarkdownView::headingSourceLines_data()
{
    QTest::addColumn<QString>("md");
    QTest::addColumn<QList<int>>("lines");

    QTest::newRow("atx") << QStringLiteral("# A\ntext\n## B\n") << QList<int>{ 0, 2 };
    QTest::newRow("setext") << QStringLiteral("Title\n=====\n\nSub\n---\n") << QList<int>{ 0, 3 };
    QTest::newRow("fence-hides-hash")
        << QStringLiteral("# A\n```\n# not heading\n```\n# B\n") << QList<int>{ 0, 4 };
    QTest::newRow("tilde-fence")
        << QStringLiteral("~~~\n# x\n~~~\n# B\n") << QList<int>{ 3 };
    QTest::newRow("front-matter-offset")
        << QStringLiteral("---\ntitle: x\n---\n# A\n") << QList<int>{ 3 };
    QTest::newRow("list-then-hr-is-not-setext")
        << QStringLiteral("- item\n---\n# A\n") << QList<int>{ 2 };
    QTest::newRow("indent-limit")
        << QStringLiteral("    # code\n   # ok\n") << QList<int>{ 1 };
    QTest::newRow("hash-needs-space")
        << QStringLiteral("#hashtag\n# real\n") << QList<int>{ 1 };
}

void TestMarkdownView::headingSourceLines()
{
    QFETCH(QString, md);
    QFETCH(QList<int>, lines);
    QCOMPARE(MarkdownView::headingSourceLines(md), lines);
}

// 目錄點選時，編輯器靠 headingSourceLines() 找行號；數量必須和預覽的標題一致，否則會跳錯行
void TestMarkdownView::headingSourceLinesMatchRenderedHeadings_data()
{
    QTest::addColumn<QString>("file");
    QTest::newRow("sample.md") << QStringLiteral("samples/sample.md");
    QTest::newRow("sample-en.md") << QStringLiteral("samples/sample-en.md");
    QTest::newRow("second.md") << QStringLiteral("samples/second.md");
    QTest::newRow("README.md") << QStringLiteral("README.md");
    QTest::newRow("MODULES.md") << QStringLiteral("MODULES.md");
    QTest::newRow("STORE_SUBMISSION.md") << QStringLiteral("msix/STORE_SUBMISSION.md");
}

void TestMarkdownView::headingSourceLinesMatchRenderedHeadings()
{
    QFETCH(QString, file);
    const QString path = TestUtil::sourceDir() + QLatin1Char('/') + file;
    const QString md = QString::fromUtf8(TestUtil::readBytes(path));
    if (md.isEmpty())
        QSKIP(qUtf8Printable(QStringLiteral("找不到 %1").arg(path)));
    MarkdownView *v = makeView(md, QFileInfo(path).absolutePath());
    const QList<int> lines = MarkdownView::headingSourceLines(md);
    QCOMPARE(lines.size(), v->headings().size());
    const QStringList rows = md.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        const QString row = rows.value(lines[i]);
        QVERIFY2(row.contains(v->headings()[i].text.left(2)),
                 qUtf8Printable(QStringLiteral("第 %1 個標題：行「%2」≠「%3」").arg(i).arg(row, v->headings()[i].text)));
    }
}

// 容器（引用、清單）內的標題：預覽與目錄有列出，headingSourceLines() 也必須算到，且行號正確。
// 1.3.1 以前沒處理（MODULES.md K1）：編輯模式點目錄時，這種標題之後的每一項都跳錯行。1.3.2 修正。
void TestMarkdownView::headingsInsideContainers_data()
{
    QTest::addColumn<QString>("md");
    QTest::newRow("c01") << QStringLiteral("# A\n\n> # Q\n\n# B\n");
    QTest::newRow("c02") << QStringLiteral("# A\n\n- # L\n\n# B\n");
    QTest::newRow("c03") << QStringLiteral("# A\n\n1. # N\n\n# B\n");
    QTest::newRow("c04") << QStringLiteral("# A\n\n> text\n---\n\n# B\n");
    QTest::newRow("c05") << QStringLiteral("# A\n\ntext\n> ---\n\n# B\n");
    QTest::newRow("c06") << QStringLiteral("# A\n\n> Sub\n> ---\n\n# B\n");
    QTest::newRow("c07") << QStringLiteral("Para\n===\n\n- item\n---\n# C\n");
    QTest::newRow("c08") << QStringLiteral("# A\n\n> > # QQ\n\n# B\n");
    QTest::newRow("c09") << QStringLiteral("# A\n\n> - # QL\n\n# B\n");
    QTest::newRow("c10") << QStringLiteral("# A\n\n- > # LQ\n\n# B\n");
    QTest::newRow("c11") << QStringLiteral("# A\n\n>#NoSpace\n\n# B\n");
    QTest::newRow("c12") << QStringLiteral("# A\n\n> #hashtag\n\n# B\n");
    QTest::newRow("c13") << QStringLiteral("# A\n\n> ```\n> # in quoted code\n> ```\n\n# B\n");
    QTest::newRow("c14") << QStringLiteral("# A\n\n> ```\n> # unclosed quoted code\n\nafter quote\n\n# B\n");
    QTest::newRow("c15") << QStringLiteral("# A\n\n- ```\n  # in list code\n  ```\n\n# B\n");
    QTest::newRow("c16") << QStringLiteral("# A\n\n* * *\n\n# B\n");
    QTest::newRow("c17") << QStringLiteral("# A\n\n- - -\n\n# B\n");
    QTest::newRow("c18") << QStringLiteral("# A\n\n-\n# B\n");
    QTest::newRow("c19") << QStringLiteral("# A\n\n- item\n\n  # continuation heading\n\n# B\n");
    QTest::newRow("c20") << QStringLiteral("# A\n\n> Title\n> =====\n\n# B\n");
    QTest::newRow("c21") << QStringLiteral("# A\n\n>\n> # after empty quote line\n\n# B\n");
    QTest::newRow("c22") << QStringLiteral("# A\n\n- [ ] # task\n\n# B\n");
    QTest::newRow("c23") << QStringLiteral("# A\n\n+ # plus\n\n# B\n");
    QTest::newRow("c24") << QStringLiteral("# A\n\n10. # ten\n\n# B\n");
    QTest::newRow("c25") << QStringLiteral("# A\n\n    > # indented code\n\n# B\n");
    QTest::newRow("c26") << QStringLiteral("# A\n\n```\n> # in code\n- # in code\n```\n\n# B\n");
    QTest::newRow("c27") << QStringLiteral("# A\n\n> # Q1\n> text\n> ## Q2\n\n# B\n");
    QTest::newRow("c28") << QStringLiteral("# A\n\n-\t# tab\n\n# B\n");
    QTest::newRow("c29") << QStringLiteral("---\ntitle: x\n---\n> # fm quote\n\n# B\n");
}

void TestMarkdownView::headingsInsideContainers()
{
    QFETCH(QString, md);
    MarkdownView *v = makeView(md);
    const QList<int> lines = MarkdownView::headingSourceLines(md);
    QCOMPARE(lines.size(), v->headings().size());
    const QStringList rows = md.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        const QString text = v->headings().at(i).text;
        // setext 標題（Title / ===）的行號指向文字那一行
        QVERIFY2(rows.value(lines.at(i)).contains(text),
                 qUtf8Printable(QStringLiteral("第 %1 個標題「%2」對到第 %3 行「%4」")
                                .arg(i).arg(text).arg(lines.at(i)).arg(rows.value(lines.at(i)))));
    }
}

// ---------------------------------------------------------------------------

void TestMarkdownView::scrollToFragment()
{
    MarkdownView *v = makeView(longDocument(40));
    QScrollBar *sb = v->verticalScrollBar();
    QVERIFY(sb->maximum() > 0);

    QVERIFY(v->scrollToFragment(QStringLiteral("section-30")));
    QVERIFY(sb->value() > 0);
    QCOMPARE(v->currentHeading(), 29);

    QVERIFY(v->scrollToFragment(QStringLiteral("Section 5"))); // 也接受原始標題文字
    QCOMPARE(v->currentHeading(), 4);

    QVERIFY(!v->scrollToFragment(QStringLiteral("no-such-heading")));
    QVERIFY(v->scrollToFragment(QString()));
    QCOMPARE(sb->value(), 0);
}

void TestMarkdownView::currentHeadingFollowsScroll()
{
    MarkdownView *v = makeView(longDocument(30));
    QSignalSpy spy(v, &MarkdownView::currentHeadingChanged);
    QCOMPARE(v->currentHeading(), 0);
    v->verticalScrollBar()->setValue(v->verticalScrollBar()->maximum());
    QVERIFY(spy.count() >= 1);
    QCOMPARE(v->currentHeading(), 29);
    v->verticalScrollBar()->setValue(0);
    QCOMPARE(v->currentHeading(), 0);

    // 結尾有好幾個很短的小節：捲到底時這些標題到不了畫面頂端，仍要以畫面內最後一個為準
    v->renderMarkdown(longDocument(30) + QStringLiteral("## 附錄一\n\n## 附錄二\n\n## 附錄三\n"), QString(), false);
    v->verticalScrollBar()->setValue(v->verticalScrollBar()->maximum());
    QCOMPARE(v->headings().size(), 33);
    QCOMPARE(v->currentHeading(), 32);
}

void TestMarkdownView::keepScrollOnRerender()
{
    MarkdownView *v = makeView(longDocument(30));
    v->verticalScrollBar()->setValue(v->verticalScrollBar()->maximum() / 2);
    const int before = v->verticalScrollBar()->value();
    QVERIFY(before > 0);
    v->renderMarkdown(longDocument(30) + QStringLiteral("\n多一行\n"), QString(), true);
    QCOMPARE(v->verticalScrollBar()->value(), before);
    v->renderMarkdown(longDocument(30), QString(), false);
    QCOMPARE(v->verticalScrollBar()->value(), 0);
}

void TestMarkdownView::scrollRatioRoundTrip()
{
    MarkdownView *v = makeView(longDocument(30));
    v->setScrollRatio(0.5);
    QVERIFY(qAbs(v->scrollRatio() - 0.5) < 0.01);
    v->setScrollRatio(2.0); // 超出範圍要夾住
    QCOMPARE(v->scrollRatio(), 1.0);
    v->setScrollRatio(-1.0);
    QCOMPARE(v->scrollRatio(), 0.0);
}

// ---------------------------------------------------------------------------

void TestMarkdownView::relativeMarkdownLinkEmitsSignal()
{
    const QString base = m_dir.path();
    MarkdownView *v = makeView(QStringLiteral("[x](sub/other.md#第二節)"), base);
    QSignalSpy spy(v, &MarkdownView::markdownLinkActivated);
    emit v->anchorClicked(QUrl(QStringLiteral("sub/other.md#第二節")));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(QFileInfo(spy.at(0).at(0).toString()), QFileInfo(base + QStringLiteral("/sub/other.md")));
    QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("第二節"));

    // 檔名有空白（%20）
    emit v->anchorClicked(QUrl(QStringLiteral("my%20notes.markdown")));
    QCOMPARE(spy.count(), 2);
    QCOMPARE(QFileInfo(spy.at(1).at(0).toString()).fileName(), QStringLiteral("my notes.markdown"));
}

void TestMarkdownView::fragmentLinkScrollsWithoutSignal()
{
    MarkdownView *v = makeView(longDocument(30));
    QSignalSpy spy(v, &MarkdownView::markdownLinkActivated);
    emit v->anchorClicked(QUrl(QStringLiteral("#section-20")));
    QCOMPARE(spy.count(), 0);
    QCOMPARE(v->currentHeading(), 19);
}

void TestMarkdownView::relativeImageIsLoaded()
{
    const QString samples = TestUtil::sourceDir() + QStringLiteral("/samples");
    if (!QFileInfo::exists(samples + QStringLiteral("/images/chart.png")))
        QSKIP("samples/images/chart.png 不存在");
    MarkdownView *v = makeView(QStringLiteral("前\n\n![圖](images/chart.png)\n\n後\n"), samples);
    const QVariant res = v->document()->resource(QTextDocument::ImageResource,
                                                 QUrl(QStringLiteral("images/chart.png")));
    QVERIFY(!res.value<QImage>().isNull());
}

void TestMarkdownView::remoteImageIsNotDownloaded()
{
    MarkdownView *v = makeView(QStringLiteral("![x](https://example.com/a.png)\n\nAFTER\n"));
    const QVariant res = v->document()->resource(QTextDocument::ImageResource,
                                                 QUrl(QStringLiteral("https://example.com/a.png")));
    QVERIFY(res.value<QImage>().isNull());
    QVERIFY(plain(v).contains(QStringLiteral("AFTER")));
}

void TestMarkdownView::zoomIsClamped()
{
    MarkdownView *v = makeView(QStringLiteral("# A\n"));
    const qreal base = v->font().pointSizeF();
    v->setZoomStep(3);
    QCOMPARE(v->zoomStep(), 3);
    QCOMPARE(v->font().pointSizeF(), base + 3);
    v->setZoomStep(100);
    QCOMPARE(v->zoomStep(), 24);
    v->setZoomStep(-100);
    QCOMPARE(v->zoomStep(), -6);
}

void TestMarkdownView::paletteChangeRebuilds()
{
    MarkdownView *v = makeView(QStringLiteral("# A\n\n```\ncode\n```\n"));
    QSignalSpy spy(v, &MarkdownView::rebuilt);
    QPalette p = v->palette();
    p.setColor(QPalette::Base, Qt::black);
    p.setColor(QPalette::Text, Qt::white);
    v->setPalette(p);
    QVERIFY(spy.count() >= 1);
    QCOMPARE(v->headings().size(), 1);
}

void TestMarkdownView::largeDocumentRendersInTime()
{
    const QString md = longDocument(1500); // 約 6,000 段、30 萬字元
    QElapsedTimer t;
    t.start();
    MarkdownView *v = makeView(md);
    const qint64 ms = t.elapsed();
    qInfo("1500 節文件渲染耗時 %lld ms", ms);
    QCOMPARE(v->headings().size(), 1500);
    QVERIFY2(ms < 20000, qUtf8Printable(QStringLiteral("耗時 %1 ms").arg(ms)));
}

QTEST_MAIN(TestMarkdownView)
#include "tst_markdownview.moc"
