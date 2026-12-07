// M6 FindBar：搜尋列
#include "testutil.h"
#include "findbar.h"

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QTest>

class TestFindBar : public QObject
{
    Q_OBJECT

private slots:
    void startsHidden();
    void activateFillsSelection();
    void multiLineSelectionIsIgnored();
    void keys();
    void typingEmitsSearchChanged();
    void resultLabel();
};

void TestFindBar::startsHidden()
{
    FindBar bar;
    QVERIFY(bar.isHidden());
}

void TestFindBar::activateFillsSelection()
{
    QWidget host;
    auto *bar = new FindBar(&host);
    host.show();
    bar->activate(QStringLiteral("關鍵字"));
    QVERIFY(bar->isVisible());
    QCOMPARE(bar->text(), QStringLiteral("關鍵字"));
    bar->activate(QString()); // 沒有選取文字：保留上次的搜尋字
    QCOMPARE(bar->text(), QStringLiteral("關鍵字"));
}

void TestFindBar::multiLineSelectionIsIgnored()
{
    FindBar bar;
    bar.activate(QStringLiteral("a"));
    bar.activate(QStringLiteral("x") + QChar(QChar::ParagraphSeparator) + QStringLiteral("y"));
    QCOMPARE(bar.text(), QStringLiteral("a"));
}

void TestFindBar::keys()
{
    QWidget host;
    auto *bar = new FindBar(&host);
    host.show();
    bar->activate(QStringLiteral("a"));
    QLineEdit *edit = bar->findChild<QLineEdit *>();
    QVERIFY(edit);

    QSignalSpy next(bar, &FindBar::findNext);
    QSignalSpy prev(bar, &FindBar::findPrevious);
    QSignalSpy closed(bar, &FindBar::closed);
    QTest::keyClick(edit, Qt::Key_Return);
    QTest::keyClick(edit, Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClick(edit, Qt::Key_Enter);
    QCOMPARE(next.count(), 2);
    QCOMPARE(prev.count(), 1);
    QTest::keyClick(edit, Qt::Key_Escape);
    QCOMPARE(closed.count(), 1);
    QVERIFY(bar->isHidden());
}

void TestFindBar::typingEmitsSearchChanged()
{
    FindBar bar;
    QSignalSpy spy(&bar, &FindBar::searchChanged);
    bar.findChild<QLineEdit *>()->setText(QStringLiteral("abc"));
    bar.findChild<QCheckBox *>()->setChecked(true);
    QCOMPARE(spy.count(), 2);
    QVERIFY(bar.caseSensitive());
}

void TestFindBar::resultLabel()
{
    FindBar bar;
    bar.activate(QStringLiteral("abc"));
    QLabel *status = nullptr;
    for (QLabel *l : bar.findChildren<QLabel *>())
        if (l->text().isEmpty())
            status = l;
    QVERIFY(status);
    bar.setResult(3);
    QVERIFY(status->text().contains(QLatin1Char('3')));
    bar.setResult(0);
    QVERIFY(!status->text().isEmpty());
    QVERIFY(!bar.findChild<QLineEdit *>()->styleSheet().isEmpty()); // 找不到：紅底
    bar.setResult(-1);
    QVERIFY(status->text().isEmpty());
    QVERIFY(bar.findChild<QLineEdit *>()->styleSheet().isEmpty());
}

QTEST_MAIN(TestFindBar)
#include "tst_findbar.moc"
