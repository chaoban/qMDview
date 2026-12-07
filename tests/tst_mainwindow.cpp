// M11 MainWindow 整合測試：分頁、開檔／存檔、檔案監看、session、搜尋、目錄、縮放、拖放
//
// 只用公開介面與 .ui 物件名稱操作（findChild），不依賴 MainWindow 的私有成員。
// QSettings 導向暫存資料夾，不會動到正式程式的設定。
#include "testutil.h"
#include "documenttab.h"
#include "findbar.h"
#include "mainwindow.h"
#include "markdownview.h"
#include "tocwidget.h"

#include <QAction>
#include <QCheckBox>
#include <QDockWidget>
#include <QDropEvent>
#include <QFileSystemModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QTextBlock>
#include <QTreeView>
#include <QTreeWidgetItemIterator>

class TestMainWindow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    // 分頁
    void startupHasOneBlankTab();
    void openFileReusesBlankTab();
    void newTabsOpenToTheRight();
    void openingSameFileSwitchesTab();
    void missingFileWarnsAndKeepsTabs();
    void duplicateFileNamesShowFolder();
    void ampersandInTabTitle();
    void closeTabAndLastTabBecomesBlank();
    void middleClickClosesTab();
    void ctrlTabCyclesTabs();

    // 未存檔、存檔
    void modifiedMarkerInTitle();
    void closeModifiedCancelKeepsTab();
    void closeModifiedDiscardKeepsFileUnchanged();
    void closeModifiedSaveWritesFile();
    void savePreservesBomAndCrlf();
    void closingWindowAsksForEachModifiedTab();

    // 檔案監看
    void externalChangeReloadsUnmodifiedTab();
    void externalChangeOnModifiedBackgroundTabIsDeferred();
    void reloadAction();

    // Session
    void sessionRestoresTabsAndCurrent();
    void sessionMigratesFrom120();
    void closingTabWritesSessionImmediately();
    void missingSessionFilesAreSkippedSilently();

    // 檢視
    void editorToggleAppliesToAllTabs();
    void cursorPositionLabel();
    void zoomAppliesToAllTabsAndIsSaved();
    void statusShowsEncoding();

    // 搜尋、目錄、連結
    void findHighlightsAndCount();
    void findHighlightsClearedOnTabSwitch();
    void tocFollowsCurrentTab();
    void tocClickScrollsPreviewAndEditor();
    void tocClickAfterQuotedHeadingHitsRightLine();
    void relativeLinkOpensNewTab();

    // 資料夾、最近檔案、拖放、新增
    void openFolderSetsFileTree();
    void recentFilesMenu();
    void dropOpensFiles();
    void newFileShowsEditor();
    void openModeSetting();

private:
    QTabWidget *tabs() const { return m_win->findChild<QTabWidget *>(QStringLiteral("tabs")); }
    DocumentTab *tab(int i) const { return qobject_cast<DocumentTab *>(tabs()->widget(i)); }
    DocumentTab *current() const { return qobject_cast<DocumentTab *>(tabs()->currentWidget()); }
    QAction *action(const char *name) const { return m_win->findChild<QAction *>(QLatin1String(name)); }
    TocWidget *toc() const { return m_win->findChild<TocWidget *>(QStringLiteral("tocTree")); }
    FindBar *findBar() const { return m_win->findChild<FindBar *>(QStringLiteral("findBar")); }
    QString statusLabels() const;
    QString file(const QString &name, const QString &content = QStringLiteral("# 標題\n\n內容\n"));
    std::unique_ptr<MainWindow> newWindow();
    QString longDoc(int sections) const;

    QTemporaryDir m_settingsDir;
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<MainWindow> m_win;
};

// ---------------------------------------------------------------------------

void TestMainWindow::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    TestUtil::isolateSettings(m_settingsDir.path());
}

void TestMainWindow::init()
{
    QSettings().clear();
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_win = newWindow();
}

void TestMainWindow::cleanup()
{
    if (m_win) {
        for (int i = 0; i < tabs()->count(); ++i)
            tab(i)->setModified(false); // 不要在解構時留下未儲存的狀態
        m_win.reset();
    }
    QCoreApplication::processEvents();
    m_dir.reset();
}

std::unique_ptr<MainWindow> TestMainWindow::newWindow()
{
    auto w = std::make_unique<MainWindow>();
    w->resize(1100, 750);
    w->show();
    if (!QTest::qWaitForWindowExposed(w.get()))
        qWarning("window not exposed");
    return w;
}

QString TestMainWindow::file(const QString &name, const QString &content)
{
    const QString path = m_dir->filePath(name);
    if (!TestUtil::writeUtf8(path, content))
        qWarning("cannot write %s", qUtf8Printable(path));
    return QFileInfo(path).absoluteFilePath();
}

QString TestMainWindow::statusLabels() const
{
    QString all;
    for (const QLabel *l : m_win->statusBar()->findChildren<QLabel *>())
        if (l->isVisible())
            all += l->text() + QLatin1Char('|');
    return all;
}

QString TestMainWindow::longDoc(int sections) const
{
    QString md;
    for (int i = 1; i <= sections; ++i) {
        md += QStringLiteral("## Section %1\n\n").arg(i);
        for (int p = 0; p < 3; ++p)
            md += QStringLiteral("段落 %1-%2 文字文字文字文字文字文字。\n\n").arg(i).arg(p);
    }
    return md;
}

// ---------------------------------------------------------------------------
// 分頁

void TestMainWindow::startupHasOneBlankTab()
{
    QCOMPARE(tabs()->count(), 1);
    QVERIFY(current()->isBlank());
    QVERIFY(!tabs()->tabBar()->isVisible());      // 只有空白分頁時隱藏分頁列
    QCOMPARE(m_win->windowTitle(), QStringLiteral("qMDView[*]"));
    QVERIFY(!action("actionClose")->isEnabled());
}

void TestMainWindow::openFileReusesBlankTab()
{
    const QString a = file(QStringLiteral("a.md"));
    QVERIFY(m_win->openFile(a));
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QFileInfo(current()->filePath()), QFileInfo(a));
    QVERIFY(m_win->windowTitle().startsWith(QStringLiteral("a.md")));
    QVERIFY(tabs()->tabBar()->isVisible());
    QVERIFY(action("actionClose")->isEnabled());
    QCOMPARE(current()->preview()->headings().size(), 1);
    QCOMPARE(toc()->topLevelItemCount(), 1);
}

void TestMainWindow::newTabsOpenToTheRight()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("c.md"))));
    QCOMPARE(tabs()->count(), 3);
    tabs()->setCurrentIndex(0);
    QVERIFY(m_win->openFile(file(QStringLiteral("d.md"))));
    QCOMPARE(tabs()->currentIndex(), 1);            // 插在目前分頁右邊
    QCOMPARE(QFileInfo(tab(1)->filePath()).fileName(), QStringLiteral("d.md"));
}

void TestMainWindow::openingSameFileSwitchesTab()
{
    const QString a = file(QStringLiteral("a.md"));
    QVERIFY(m_win->openFile(a));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QVERIFY(m_win->openFile(a));
    QCOMPARE(tabs()->count(), 2);
    QCOMPARE(tabs()->currentIndex(), 0);
    // 不同寫法的同一路徑
    QVERIFY(m_win->openFile(m_dir->path() + QStringLiteral("/./a.md")));
    QCOMPARE(tabs()->count(), 2);
#ifdef Q_OS_WIN
    QVERIFY(m_win->openFile(a.toUpper()));           // Windows 路徑不分大小寫
    QCOMPARE(tabs()->count(), 2);
#endif
}

void TestMainWindow::missingFileWarnsAndKeepsTabs()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Ok);
    QVERIFY(!m_win->openFile(m_dir->filePath(QStringLiteral("nope.md"))));
    QVERIFY(*answered);
    QCOMPARE(tabs()->count(), 1);
}

void TestMainWindow::duplicateFileNamesShowFolder()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("docs1/README.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("docs2/README.md"))));
    QVERIFY(tabs()->tabText(0).contains(QStringLiteral("docs1")));
    QVERIFY(tabs()->tabText(1).contains(QStringLiteral("docs2")));
    QVERIFY(m_win->openFile(file(QStringLiteral("other.md"))));
    QCOMPARE(tabs()->tabText(2), QStringLiteral("other.md"));
}

void TestMainWindow::ampersandInTabTitle()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("R&D.md"))));
    QCOMPARE(tabs()->tabText(0), QStringLiteral("R&&D.md")); // & 不可變成助記鍵
}

void TestMainWindow::closeTabAndLastTabBecomesBlank()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    action("actionClose")->trigger();
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QFileInfo(current()->filePath()).fileName(), QStringLiteral("a.md"));

    action("actionClose")->trigger();               // 最後一個：清空，不關視窗
    QCOMPARE(tabs()->count(), 1);
    QVERIFY(current()->isBlank());
    QCOMPARE(m_win->windowTitle(), QStringLiteral("qMDView[*]"));
    QCOMPARE(toc()->topLevelItemCount(), 0);
    QVERIFY(!tabs()->tabBar()->isVisible());
    QVERIFY(!statusLabels().contains(QStringLiteral("UTF-8")));
}

void TestMainWindow::middleClickClosesTab()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QTabBar *bar = tabs()->tabBar();
    QTest::mouseClick(bar, Qt::MiddleButton, {}, bar->tabRect(0).center());
    QTRY_COMPARE(tabs()->count(), 1);
    QCOMPARE(QFileInfo(current()->filePath()).fileName(), QStringLiteral("b.md"));
}

void TestMainWindow::ctrlTabCyclesTabs()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QAction *next = nullptr;
    QAction *prev = nullptr;
    for (QAction *a : m_win->findChildren<QAction *>()) {
        if (a->shortcuts().contains(QKeySequence(Qt::CTRL | Qt::Key_Tab)))
            next = a;
        if (a->shortcuts().contains(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab)))
            prev = a;
    }
    QVERIFY(next && prev);
    QCOMPARE(tabs()->currentIndex(), 1);
    next->trigger();
    QCOMPARE(tabs()->currentIndex(), 0);            // 繞回第一個
    prev->trigger();
    QCOMPARE(tabs()->currentIndex(), 1);
}

// ---------------------------------------------------------------------------
// 未存檔、存檔

void TestMainWindow::modifiedMarkerInTitle()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    current()->editor()->insertPlainText(QStringLiteral("x"));
    QVERIFY(tabs()->tabText(0).endsWith(QStringLiteral(" ●")));
    QVERIFY(m_win->isWindowModified());
    current()->setModified(false);
    QCOMPARE(tabs()->tabText(0), QStringLiteral("a.md"));
}

void TestMainWindow::closeModifiedCancelKeepsTab()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    current()->editor()->insertPlainText(QStringLiteral("x"));
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Cancel);
    action("actionClose")->trigger();
    QVERIFY(*answered);
    QCOMPARE(tabs()->count(), 2);
    QVERIFY(current()->isModified());
}

void TestMainWindow::closeModifiedDiscardKeepsFileUnchanged()
{
    const QString a = file(QStringLiteral("a.md"), QStringLiteral("原始內容\n"));
    QVERIFY(m_win->openFile(a));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    tabs()->setCurrentIndex(0);
    current()->editor()->insertPlainText(QStringLiteral("修改"));
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Discard);
    action("actionClose")->trigger();
    QVERIFY(*answered);
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QString::fromUtf8(TestUtil::readBytes(a)), QStringLiteral("原始內容\n"));
}

void TestMainWindow::closeModifiedSaveWritesFile()
{
    const QString a = file(QStringLiteral("a.md"), QStringLiteral("原始\n"));
    QVERIFY(m_win->openFile(a));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    tabs()->setCurrentIndex(0);
    current()->editor()->moveCursor(QTextCursor::End);
    current()->editor()->insertPlainText(QStringLiteral("新增\n"));
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Save);
    action("actionClose")->trigger();
    QVERIFY(*answered);
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QString::fromUtf8(TestUtil::readBytes(a)), QStringLiteral("原始\n新增\n"));
}

void TestMainWindow::savePreservesBomAndCrlf()
{
    const QString a = m_dir->filePath(QStringLiteral("bom.md"));
    QVERIFY(TestUtil::writeBytes(a, QByteArray("\xEF\xBB\xBF# T\r\n\r\nline\r\n")));
    QVERIFY(m_win->openFile(a));
    QVERIFY(statusLabels().contains(QStringLiteral("UTF-8 BOM · CRLF")));
    current()->editor()->moveCursor(QTextCursor::End);
    current()->editor()->insertPlainText(QStringLiteral("新行\n"));
    action("actionSave")->trigger();
    QVERIFY(!current()->isModified());
    const QByteArray bytes = TestUtil::readBytes(a);
    QCOMPARE(bytes, QByteArray("\xEF\xBB\xBF# T\r\n\r\nline\r\n") + QStringLiteral("新行\r\n").toUtf8());
}

void TestMainWindow::closingWindowAsksForEachModifiedTab()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    tab(0)->editor()->insertPlainText(QStringLiteral("x"));
    tab(1)->editor()->insertPlainText(QStringLiteral("y"));

    auto first = TestUtil::answerNextMessageBox(QMessageBox::Cancel);
    QVERIFY(!m_win->close());                       // 第一個就取消：視窗不關
    QVERIFY(*first);
    QVERIFY(m_win->isVisible());
    QCOMPARE(tabs()->count(), 2);
}

// ---------------------------------------------------------------------------
// 檔案監看

void TestMainWindow::externalChangeReloadsUnmodifiedTab()
{
    const QString a = file(QStringLiteral("a.md"), QStringLiteral("# 舊\n"));
    QVERIFY(m_win->openFile(a));
    QTest::qWait(100);
    QVERIFY(TestUtil::writeUtf8(a, QStringLiteral("# 新的標題\n\n## 第二節\n")));
    QTRY_COMPARE_WITH_TIMEOUT(current()->editor()->toPlainText(), QStringLiteral("# 新的標題\n\n## 第二節\n"), 5000);
    QVERIFY(!current()->isModified());
    QTRY_COMPARE(toc()->topLevelItemCount(), 1);
    QCOMPARE(current()->preview()->headings().size(), 2);
}

void TestMainWindow::externalChangeOnModifiedBackgroundTabIsDeferred()
{
    const QString a = file(QStringLiteral("a.md"), QStringLiteral("# A\n"));
    QVERIFY(m_win->openFile(a));
    current()->editor()->moveCursor(QTextCursor::End);
    current()->editor()->insertPlainText(QStringLiteral("我的修改\n"));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));   // a 變成背景分頁
    QTest::qWait(100);

    QVERIFY(TestUtil::writeUtf8(a, QStringLiteral("# A 外部修改\n")));
    QTRY_VERIFY_WITH_TIMEOUT(tab(0)->reloadPending(), 5000);
    QVERIFY(!tabs()->tabIcon(0).isNull());          // 警告圖示
    QVERIFY(tab(0)->editor()->toPlainText().contains(QStringLiteral("我的修改")));

    // 切回 a：詢問是否重新載入；按「否」保留自己的修改
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::No);
    tabs()->setCurrentIndex(0);
    QTRY_VERIFY(*answered);
    QVERIFY(!tab(0)->reloadPending());
    QVERIFY(tabs()->tabIcon(0).isNull());
    QVERIFY(tab(0)->editor()->toPlainText().contains(QStringLiteral("我的修改")));
}

void TestMainWindow::reloadAction()
{
    const QString a = file(QStringLiteral("a.md"), QStringLiteral("v1\n"));
    QVERIFY(m_win->openFile(a));
    current()->editor()->insertPlainText(QStringLiteral("local "));
    QVERIFY(TestUtil::writeUtf8(a, QStringLiteral("v2\n")));
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Yes); // 放棄未儲存的變更？
    action("actionReload")->trigger();
    QTRY_COMPARE(current()->editor()->toPlainText(), QStringLiteral("v2\n"));
    QVERIFY(!current()->isModified());
    Q_UNUSED(answered);
}

// ---------------------------------------------------------------------------
// Session

void TestMainWindow::sessionRestoresTabsAndCurrent()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("c.md"))));
    tabs()->setCurrentIndex(1);
    QVERIFY(m_win->close());
    m_win.reset();

    m_win = newWindow();
    m_win->restoreLastSession();
    QCOMPARE(tabs()->count(), 3);
    QCOMPARE(QFileInfo(current()->filePath()).fileName(), QStringLiteral("b.md"));
    QCOMPARE(QFileInfo(tab(0)->filePath()).fileName(), QStringLiteral("a.md"));
    QCOMPARE(QFileInfo(tab(2)->filePath()).fileName(), QStringLiteral("c.md"));
}

void TestMainWindow::sessionMigratesFrom120()
{
    const QString a = file(QStringLiteral("old.md"));
    m_win.reset();
    QSettings().clear();
    QSettings().setValue(QStringLiteral("session/file"), a);   // 1.2.0 以前的鍵

    m_win = newWindow();
    m_win->restoreLastSession();
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QFileInfo(current()->filePath()), QFileInfo(a));
    QVERIFY(m_win->close());
    QVERIFY(!QSettings().contains(QStringLiteral("session/file")));   // 寫入新格式後刪除舊鍵
    QCOMPARE(QSettings().value(QStringLiteral("session/files")).toStringList().size(), 1);
}

void TestMainWindow::closingTabWritesSessionImmediately()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    action("actionClose")->trigger();
    const QStringList files = QSettings().value(QStringLiteral("session/files")).toStringList();
    QCOMPARE(files.size(), 1);
    QCOMPARE(QFileInfo(files.first()).fileName(), QStringLiteral("a.md"));
}

void TestMainWindow::missingSessionFilesAreSkippedSilently()
{
    const QString a = file(QStringLiteral("a.md"));
    m_win.reset();
    QSettings().setValue(QStringLiteral("session/files"),
                         QStringList{ m_dir->filePath(QStringLiteral("deleted.md")), a });
    QSettings().setValue(QStringLiteral("session/current"), 1);
    m_win = newWindow();
    auto answered = TestUtil::answerNextMessageBox(QMessageBox::Ok, 500);
    m_win->restoreLastSession();
    QTest::qWait(600);
    QVERIFY(!*answered);                            // 不可跳出「找不到檔案」
    QCOMPARE(tabs()->count(), 1);
    QCOMPARE(QFileInfo(current()->filePath()), QFileInfo(a));
}

// ---------------------------------------------------------------------------
// 檢視

void TestMainWindow::editorToggleAppliesToAllTabs()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    action("actionToggleEditor")->setChecked(true);
    QVERIFY(tab(0)->isEditorShown());
    QVERIFY(tab(1)->isEditorShown());
    QVERIFY(m_win->openFile(file(QStringLiteral("c.md"))));
    QVERIFY(tab(2)->isEditorShown());                // 新分頁沿用全域設定
    action("actionToggleEditor")->setChecked(false);
    for (int i = 0; i < 3; ++i)
        QVERIFY(!tab(i)->isEditorShown());
}

void TestMainWindow::cursorPositionLabel()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"), QStringLiteral("第一行\n第二行\n"))));
    QVERIFY(!statusLabels().contains(QStringLiteral("1，")));       // 編輯器隱藏時不顯示
    action("actionToggleEditor")->setChecked(true);
    QTextCursor c = current()->editor()->textCursor();
    c.setPosition(current()->editor()->document()->findBlockByNumber(1).position() + 2);
    current()->editor()->setTextCursor(c);
    QVERIFY2(statusLabels().contains(QStringLiteral("2")) && statusLabels().contains(QStringLiteral("3")),
             qUtf8Printable(statusLabels()));             // 行 2，欄 3
}

void TestMainWindow::zoomAppliesToAllTabsAndIsSaved()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    action("actionZoomIn")->trigger();
    action("actionZoomIn")->trigger();
    QCOMPARE(tab(0)->preview()->zoomStep(), 2);
    QCOMPARE(tab(1)->preview()->zoomStep(), 2);
    for (int i = 0; i < 40; ++i)
        action("actionZoomIn")->trigger();
    QCOMPARE(tab(0)->preview()->zoomStep(), 24);       // 上限
    action("actionZoomReset")->trigger();
    QCOMPARE(tab(1)->preview()->zoomStep(), 0);
    action("actionZoomOut")->trigger();
    QVERIFY(m_win->close());
    QCOMPARE(QSettings().value(QStringLiteral("view/zoom")).toInt(), -1);
}

void TestMainWindow::statusShowsEncoding()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY2(statusLabels().contains(QStringLiteral("UTF-8 · LF")), qUtf8Printable(statusLabels()));
}

// ---------------------------------------------------------------------------
// 搜尋、目錄、連結

void TestMainWindow::findHighlightsAndCount()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"), QStringLiteral("apple 一\n\napple 二\n\nApple 三\n"))));
    action("actionFind")->trigger();
    QVERIFY(findBar()->isVisible());
    findBar()->findChild<QLineEdit *>()->setText(QStringLiteral("apple"));
    QCOMPARE(current()->preview()->extraSelections().size(), 3);   // 預設不分大小寫
    findBar()->findChild<QCheckBox *>()->setChecked(true);
    QCOMPARE(current()->preview()->extraSelections().size(), 2);
    QTest::keyClick(findBar()->findChild<QLineEdit *>(), Qt::Key_Escape);
    QCOMPARE(current()->preview()->extraSelections().size(), 0);
}

void TestMainWindow::findHighlightsClearedOnTabSwitch()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"), QStringLiteral("kiwi kiwi\n"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"), QStringLiteral("kiwi\n"))));
    action("actionFind")->trigger();
    findBar()->findChild<QLineEdit *>()->setText(QStringLiteral("kiwi"));
    QCOMPARE(tab(1)->preview()->extraSelections().size(), 1);
    tabs()->setCurrentIndex(0);
    QCOMPARE(tab(1)->preview()->extraSelections().size(), 0);    // 舊分頁清除
    QCOMPARE(tab(0)->preview()->extraSelections().size(), 2);    // 新分頁重算
}

void TestMainWindow::tocFollowsCurrentTab()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"), QStringLiteral("# A1\n\n# A2\n"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"), QStringLiteral("# B1\n\n# B2\n\n# B3\n"))));
    QCOMPARE(toc()->topLevelItemCount(), 3);
    tabs()->setCurrentIndex(0);
    QCOMPARE(toc()->topLevelItemCount(), 2);
    QCOMPARE(toc()->topLevelItem(0)->text(0), QStringLiteral("A1"));
}

void TestMainWindow::tocClickScrollsPreviewAndEditor()
{
    const QString md = longDoc(40);
    QVERIFY(m_win->openFile(file(QStringLiteral("long.md"), md)));
    action("actionToggleEditor")->setChecked(true);
    QTest::qWait(50);
    QTreeWidgetItem *item = toc()->topLevelItem(29);
    QVERIFY(item);
    emit toc()->itemClicked(item, 0);
    QVERIFY(current()->preview()->verticalScrollBar()->value() > 0);
    QCOMPARE(current()->preview()->currentHeading(), 29);
    const QList<int> lines = MarkdownView::headingSourceLines(md);
    QCOMPARE(current()->editor()->textCursor().blockNumber(), lines.at(29));
}

// 1.3.2 修正（K1）：引用／清單內的標題之後，編輯器要跳到正確的行
void TestMainWindow::tocClickAfterQuotedHeadingHitsRightLine()
{
    const QString md = QStringLiteral("# 開頭\n\n> # 引用內標題\n\n- # 清單內標題\n\n文字\n\n# 結尾\n");
    QVERIFY(m_win->openFile(file(QStringLiteral("k1.md"), md)));
    action("actionToggleEditor")->setChecked(true);
    QTest::qWait(50);
    QCOMPARE(current()->preview()->headings().size(), 4);
    const QStringList rows = md.split(QLatin1Char('\n'));
    const QStringList expected{ QStringLiteral("開頭"), QStringLiteral("引用內標題"),
                                QStringLiteral("清單內標題"), QStringLiteral("結尾") };
    for (int i = 0; i < 4; ++i) {
        // 目錄是樹狀（引用內的 H1 也是第一層），直接依索引找項目
        QTreeWidgetItemIterator it(toc());
        QTreeWidgetItem *item = nullptr;
        for (; *it; ++it)
            if ((*it)->data(0, Qt::UserRole).toInt() == i)
                item = *it;
        QVERIFY(item);
        emit toc()->itemClicked(item, 0);
        const int line = current()->editor()->textCursor().blockNumber();
        QVERIFY2(rows.value(line).contains(expected.at(i)),
                 qUtf8Printable(QStringLiteral("點第 %1 項，編輯器在第 %2 行「%3」").arg(i).arg(line).arg(rows.value(line))));
    }
}

void TestMainWindow::relativeLinkOpensNewTab()
{
    file(QStringLiteral("b.md"), QStringLiteral("# B\n\n## 第二節\n"));
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"), QStringLiteral("[去 b](b.md#第二節)\n"))));
    emit current()->preview()->anchorClicked(QUrl(QStringLiteral("b.md#第二節")));
    QCOMPARE(tabs()->count(), 2);
    QCOMPARE(QFileInfo(current()->filePath()).fileName(), QStringLiteral("b.md"));
    // 再點一次：只切換，不重複開
    tabs()->setCurrentIndex(0);
    emit current()->preview()->anchorClicked(QUrl(QStringLiteral("b.md")));
    QCOMPARE(tabs()->count(), 2);
    QCOMPARE(tabs()->currentIndex(), 1);
}

// ---------------------------------------------------------------------------
// 資料夾、最近檔案、拖放、新增

void TestMainWindow::openFolderSetsFileTree()
{
    file(QStringLiteral("proj/a.md"));
    file(QStringLiteral("proj/image.png"), QStringLiteral("x"));
    const QString dir = m_dir->filePath(QStringLiteral("proj"));
    QVERIFY(m_win->openPath(dir));
    auto *tree = m_win->findChild<QTreeView *>(QStringLiteral("fileTree"));
    auto *model = qobject_cast<QFileSystemModel *>(tree->model());
    QVERIFY(model);
    QCOMPARE(QFileInfo(model->rootPath()), QFileInfo(dir));
    QVERIFY(m_win->findChild<QDockWidget *>(QStringLiteral("dockFiles"))->windowTitle().contains(QStringLiteral("proj")));
    QVERIFY(model->nameFilters().contains(QStringLiteral("*.md")));
    QCOMPARE(tabs()->count(), 1);                   // 開資料夾不開分頁
    QVERIFY(m_win->close());
    QCOMPARE(QFileInfo(QSettings().value(QStringLiteral("session/folder")).toString()), QFileInfo(dir));
}

void TestMainWindow::recentFilesMenu()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    QVERIFY(m_win->openFile(file(QStringLiteral("b.md"))));
    QMenu *recent = m_win->findChild<QMenu *>(QStringLiteral("menuRecent"));
    QVERIFY(recent);
    const QList<QAction *> acts = recent->actions();
    QVERIFY(acts.size() >= 2);
    QVERIFY(acts.at(0)->text().contains(QStringLiteral("b.md")));  // 最近的在最上面
    QVERIFY(acts.at(1)->text().contains(QStringLiteral("a.md")));
}

void TestMainWindow::dropOpensFiles()
{
    const QString a = file(QStringLiteral("drop1.md"));
    const QString b = file(QStringLiteral("drop2.markdown"));
    QMimeData mime;
    mime.setUrls({ QUrl::fromLocalFile(a), QUrl::fromLocalFile(b) });
    QDragEnterEvent enter(QPoint(50, 50), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(m_win.get(), &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(QPointF(50, 50), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(m_win.get(), &drop);
    QTRY_COMPARE(tabs()->count(), 2);
}

void TestMainWindow::newFileShowsEditor()
{
    QVERIFY(m_win->openFile(file(QStringLiteral("a.md"))));
    action("actionNew")->trigger();
    QCOMPARE(tabs()->count(), 2);
    QVERIFY(current()->filePath().isEmpty());
    QVERIFY(action("actionToggleEditor")->isChecked());
    current()->editor()->insertPlainText(QStringLiteral("# 新文件\n"));
    QVERIFY(current()->isModified());
    QTRY_COMPARE(current()->preview()->headings().size(), 1);
}

void TestMainWindow::openModeSetting()
{
    QVERIFY(!MainWindow::opensInNewWindow());       // 預設：新分頁
    QSettings().setValue(QStringLiteral("ui/openMode"), QStringLiteral("window"));
    QVERIFY(MainWindow::opensInNewWindow());
    QSettings().setValue(QStringLiteral("ui/openMode"), QStringLiteral("tab"));
    QVERIFY(!MainWindow::opensInNewWindow());
}

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
