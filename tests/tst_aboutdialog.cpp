// M10 AboutDialog：版本、發行者、授權資訊
#include "testutil.h"
#include "aboutdialog.h"

#include <QFile>
#include <QLabel>
#include <QTest>

class TestAboutDialog : public QObject
{
    Q_OBJECT

private slots:
    void showsVersionPublisherAndContact();
    void logoAndLicensesAreEmbedded();
    void versionMatchesCMake();
};

void TestAboutDialog::showsVersionPublisherAndContact()
{
    AboutDialog dlg;
    QString all;
    for (const QLabel *l : dlg.findChildren<QLabel *>())
        all += l->text() + QLatin1Char('\n');
    QVERIFY2(all.contains(QStringLiteral(APP_VERSION)), qUtf8Printable(all));
    QVERIFY(all.contains(QStringLiteral(APP_PUBLISHER)));
    QVERIFY(all.contains(QStringLiteral(APP_CONTACT_EMAIL)));
    QVERIFY(all.contains(QStringLiteral("LGPL")));
}

// 授權檔必須嵌入 exe（Qt LGPL 義務）
void TestAboutDialog::logoAndLicensesAreEmbedded()
{
    for (const char *res : { ":/images/saisai_logo.png", ":/icons/app.png",
                             ":/licenses/THIRD-PARTY-NOTICES.txt", ":/licenses/LGPL-3.0.txt",
                             ":/licenses/GPL-3.0.txt" }) {
        QFile f(QString::fromLatin1(res));
        QVERIFY2(f.open(QIODevice::ReadOnly), res);
        QVERIFY2(f.size() > 100, res);
    }
}

// 版本號唯一來源是 CMakeLists.txt；MSIX 版本 = 這個版本 + ".0"
void TestAboutDialog::versionMatchesCMake()
{
    const QString cmake = QString::fromUtf8(TestUtil::readBytes(TestUtil::sourceDir() + QStringLiteral("/CMakeLists.txt")));
    QVERIFY(cmake.contains(QStringLiteral("project(qMDView VERSION %1 ").arg(QStringLiteral(APP_VERSION))));
}

QTEST_MAIN(TestAboutDialog)
#include "tst_aboutdialog.moc"
