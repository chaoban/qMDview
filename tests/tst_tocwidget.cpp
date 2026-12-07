// M5 TocWidget：目錄樹
#include "testutil.h"
#include "tocwidget.h"

#include <QSignalSpy>
#include <QTest>

namespace {
QList<MarkdownHeading> headings(std::initializer_list<std::pair<int, const char *>> list)
{
    QList<MarkdownHeading> out;
    int i = 0;
    for (const auto &p : list)
        out.append({ p.first, QString::fromUtf8(p.second), QString(), i++ });
    return out;
}
} // namespace

class TestTocWidget : public QObject
{
    Q_OBJECT

private slots:
    void buildsNestedTree();
    void skippedLevelsNestUnderNearestParent();
    void unchangedHeadingsKeepItems();
    void clickEmitsIndex();
    void setCurrentHeadingIsSilent();
    void emptyTitlePlaceholder();
};

void TestTocWidget::buildsNestedTree()
{
    TocWidget toc;
    toc.setHeadings(headings({ { 1, "A" }, { 2, "A.1" }, { 2, "A.2" }, { 1, "B" } }));
    QCOMPARE(toc.topLevelItemCount(), 2);
    QCOMPARE(toc.topLevelItem(0)->childCount(), 2);
    QCOMPARE(toc.topLevelItem(0)->child(1)->text(0), QStringLiteral("A.2"));
    QVERIFY(toc.topLevelItem(0)->font(0).bold()); // H1 粗體
    QVERIFY(toc.topLevelItem(0)->isExpanded());
}

void TestTocWidget::skippedLevelsNestUnderNearestParent()
{
    TocWidget toc;
    toc.setHeadings(headings({ { 1, "A" }, { 3, "A..1" }, { 2, "A.1" }, { 4, "deep" } }));
    QCOMPARE(toc.topLevelItemCount(), 1);
    QTreeWidgetItem *a = toc.topLevelItem(0);
    QCOMPARE(a->childCount(), 2);                 // H3 與 H2 都掛在 H1 下
    QCOMPARE(a->child(1)->child(0)->text(0), QStringLiteral("deep"));
}

void TestTocWidget::unchangedHeadingsKeepItems()
{
    TocWidget toc;
    const auto h = headings({ { 1, "A" }, { 2, "B" } });
    toc.setHeadings(h);
    QTreeWidgetItem *before = toc.topLevelItem(0);
    toc.topLevelItem(0)->setExpanded(false);      // 使用者收合
    toc.setHeadings(h);                           // 編輯時重繪：結構沒變不可重建
    QCOMPARE(toc.topLevelItem(0), before);
    QVERIFY(!toc.topLevelItem(0)->isExpanded());

    toc.setHeadings(headings({ { 1, "A" }, { 2, "C" } }));
    QCOMPARE(toc.topLevelItem(0)->child(0)->text(0), QStringLiteral("C"));
}

void TestTocWidget::clickEmitsIndex()
{
    TocWidget toc;
    toc.setHeadings(headings({ { 1, "A" }, { 2, "B" }, { 2, "C" } }));
    QSignalSpy spy(&toc, &TocWidget::headingActivated);
    emit toc.itemClicked(toc.topLevelItem(0)->child(1), 0);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), 2);
}

void TestTocWidget::setCurrentHeadingIsSilent()
{
    TocWidget toc;
    toc.setHeadings(headings({ { 1, "A" }, { 2, "B" } }));
    QSignalSpy spy(&toc, &TocWidget::headingActivated);
    toc.setCurrentHeading(1);
    QCOMPARE(toc.currentItem()->text(0), QStringLiteral("B"));
    toc.setCurrentHeading(-1);
    QVERIFY(!toc.currentItem());
    toc.setCurrentHeading(99);
    QCOMPARE(spy.count(), 0);
}

void TestTocWidget::emptyTitlePlaceholder()
{
    TocWidget toc;
    toc.setHeadings(headings({ { 1, "" } }));
    QVERIFY(!toc.topLevelItem(0)->text(0).isEmpty());
}

QTEST_MAIN(TestTocWidget)
#include "tst_tocwidget.moc"
