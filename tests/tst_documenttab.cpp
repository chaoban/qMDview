// M7 DocumentTab：一個分頁（編輯器＋預覽＋檔案狀態）
#include "testutil.h"
#include "documenttab.h"
#include "markdownview.h"

#include <QMimeData>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSplitter>
#include <QTest>
#include <QUrl>

class TestDocumentTab : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }
    void newTabIsBlank();
    void setContentIsNotModification();
    void typingMarksModifiedAndRerenders();
    void displayNameAndBaseDir();
    void editorVisibility();
    void zoomAppliesToBoth();
    void syncScrollFollowsEditor();
    void isMarkdownFile_data();
    void isMarkdownFile();
    void droppedPathsFilter();
    void reloadPendingFlag();

private:
    QTemporaryDir m_dir;
};

void TestDocumentTab::newTabIsBlank()
{
    DocumentTab tab;
    QVERIFY(tab.isBlank());
    QVERIFY(!tab.hasDocument());
    QVERIFY(!tab.isModified());
    QVERIFY(tab.filePath().isEmpty());
    QVERIFY(!tab.isEditorShown());
    QVERIFY(tab.editor()->isHidden());
}

void TestDocumentTab::setContentIsNotModification()
{
    DocumentTab tab;
    QSignalSpy modified(&tab, &DocumentTab::modificationChanged);
    tab.setContent(QStringLiteral("# 標題\n內容\n"), false);
    QVERIFY(!tab.isModified());
    // setPlainText 過程中可能短暫變成已修改再恢復；最後一次通知必須是「未修改」
    if (!modified.isEmpty())
        QCOMPARE(modified.last().at(0).toBool(), false);
    QVERIFY(tab.hasDocument()); // 有內容就不算空白
    QCOMPARE(tab.preview()->headings().size(), 1);  // 換內容時立即重繪，不等計時器
}

void TestDocumentTab::typingMarksModifiedAndRerenders()
{
    DocumentTab tab;
    tab.resize(800, 600);
    tab.show();
    tab.setEditorVisible(true);
    tab.setContent(QStringLiteral("# A\n"), false);
    QSignalSpy modified(&tab, &DocumentTab::modificationChanged);

    tab.editor()->moveCursor(QTextCursor::End);
    tab.editor()->insertPlainText(QStringLiteral("\n## B\n"));
    QVERIFY(tab.isModified());
    QCOMPARE(modified.count(), 1);
    QCOMPARE(tab.preview()->headings().size(), 1);           // 250 ms 後才重繪
    QTRY_COMPARE_WITH_TIMEOUT(tab.preview()->headings().size(), 2, 3000);

    tab.setModified(false);
    QVERIFY(!tab.isModified());
}

void TestDocumentTab::displayNameAndBaseDir()
{
    DocumentTab tab;
    QVERIFY(!tab.displayName().isEmpty()); // 「未命名」
    tab.setFallbackBaseDir(m_dir.path());
    QCOMPARE(tab.previewBaseDir(), m_dir.path());

    const QString file = m_dir.filePath(QStringLiteral("sub/文件.md"));
    tab.setFilePath(file);
    QCOMPARE(tab.displayName(), QStringLiteral("文件.md"));
    QCOMPARE(QFileInfo(tab.previewBaseDir()), QFileInfo(m_dir.filePath(QStringLiteral("sub"))));
    QVERIFY(tab.hasDocument());
}

void TestDocumentTab::editorVisibility()
{
    DocumentTab tab;
    tab.show();
    tab.setEditorVisible(true);
    QVERIFY(tab.isEditorShown());
    QVERIFY(tab.editor()->isVisible());
    tab.setEditorVisible(false);
    QVERIFY(!tab.editor()->isVisible());
    QVERIFY(tab.preview()->isVisible());
}

void TestDocumentTab::zoomAppliesToBoth()
{
    DocumentTab tab;
    tab.setZoom(2, 11.0);
    QCOMPARE(tab.preview()->zoomStep(), 2);
    QCOMPARE(tab.editor()->font().pointSizeF(), 13.0);
    tab.setZoom(-100, 11.0); // 預覽限制在 -6；編輯器最小 6 pt
    QCOMPARE(tab.preview()->zoomStep(), -6);
    QCOMPARE(tab.editor()->font().pointSizeF(), 6.0);
}

void TestDocumentTab::syncScrollFollowsEditor()
{
    DocumentTab tab;
    tab.resize(900, 400);
    tab.show();
    tab.setEditorVisible(true);
    QString md;
    for (int i = 0; i < 200; ++i)
        md += QStringLiteral("## H%1\n\n第 %1 段\n\n").arg(i);
    tab.setContent(md, false);
    QTRY_VERIFY(tab.editor()->verticalScrollBar()->maximum() > 0);
    QVERIFY(tab.preview()->verticalScrollBar()->maximum() > 0);

    QScrollBar *esb = tab.editor()->verticalScrollBar();
    esb->setValue(esb->maximum() / 2);
    QVERIFY(qAbs(tab.preview()->scrollRatio() - 0.5) < 0.05);

    tab.setSyncScroll(false);
    esb->setValue(0);
    QVERIFY(tab.preview()->scrollRatio() > 0.3); // 關閉同步：預覽不動
}

void TestDocumentTab::isMarkdownFile_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("md") << QStringLiteral("a.md") << true;
    QTest::newRow("MD") << QStringLiteral("A.MD") << true;
    QTest::newRow("markdown") << QStringLiteral("a.markdown") << true;
    QTest::newRow("mdown") << QStringLiteral("a.mdown") << true;
    QTest::newRow("mkd") << QStringLiteral("a.mkd") << true;
    QTest::newRow("mkdn") << QStringLiteral("a.mkdn") << true;
    QTest::newRow("txt") << QStringLiteral("a.txt") << true;
    QTest::newRow("png") << QStringLiteral("a.png") << false;
    QTest::newRow("noext") << QStringLiteral("README") << false;
}

void TestDocumentTab::isMarkdownFile()
{
    QFETCH(QString, path);
    QFETCH(bool, accepted);
    QCOMPARE(DocumentTab::isMarkdownFile(path), accepted);
}

void TestDocumentTab::droppedPathsFilter()
{
    const QString md = m_dir.filePath(QStringLiteral("drop.md"));
    const QString png = m_dir.filePath(QStringLiteral("drop.png"));
    QVERIFY(TestUtil::writeUtf8(md, QStringLiteral("x")));
    QVERIFY(TestUtil::writeUtf8(png, QStringLiteral("x")));

    QMimeData mime;
    mime.setUrls({ QUrl::fromLocalFile(md), QUrl::fromLocalFile(png), QUrl::fromLocalFile(m_dir.path()),
                   QUrl(QStringLiteral("https://example.com/remote.md")) });
    const QStringList paths = DocumentTab::droppedPaths(&mime);
    QCOMPARE(paths.size(), 2); // .md 與資料夾；圖片、網址不收
    QVERIFY(paths.contains(md));

    QMimeData textOnly;
    textOnly.setText(QStringLiteral("一般文字"));
    QVERIFY(DocumentTab::droppedPaths(&textOnly).isEmpty());
    QVERIFY(DocumentTab::droppedPaths(nullptr).isEmpty());
}

void TestDocumentTab::reloadPendingFlag()
{
    DocumentTab tab;
    QVERIFY(!tab.reloadPending());
    tab.setReloadPending(true);
    QVERIFY(tab.reloadPending());
}

QTEST_MAIN(TestDocumentTab)
#include "tst_documenttab.moc"
