// M9 UiLanguage＋翻譯完整性
//   - 語言設定的存取與選擇邏輯
//   - 每個 tr() 字串都要有英文翻譯、%1/%n 等參數數量一致（新增功能忘了翻譯時會在這裡失敗）
#include "testutil.h"
#include "uilanguage.h"

#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QTest>
#include <QXmlStreamReader>

namespace {

struct TsMessage
{
    QString context;
    QString source;
    QStringList translations; // 一般字串 1 個；%n 複數形式可能多個
    bool unfinished = false;
    bool obsolete = false;
};

QList<TsMessage> parseTs(const QString &path, QString *error)
{
    QList<TsMessage> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return out;
    }
    QXmlStreamReader xml(&f);
    QString context;
    TsMessage msg;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const auto name = xml.name();
            if (name == QLatin1String("name")) {
                context = xml.readElementText();
            } else if (name == QLatin1String("message")) {
                msg = TsMessage();
                msg.context = context;
            } else if (name == QLatin1String("source")) {
                msg.source = xml.readElementText();
            } else if (name == QLatin1String("translation")) {
                const QString type = xml.attributes().value(QLatin1String("type")).toString();
                msg.unfinished = type == QLatin1String("unfinished");
                msg.obsolete = type == QLatin1String("vanished") || type == QLatin1String("obsolete");
                // 複數形式：<translation><numerusform>…</numerusform>…</translation>
                QStringList forms;
                QString direct;
                while (!(xml.isEndElement() && xml.name() == QLatin1String("translation")) && !xml.atEnd()) {
                    xml.readNext();
                    if (xml.isStartElement() && xml.name() == QLatin1String("numerusform"))
                        forms.append(xml.readElementText());
                    else if (xml.isCharacters())
                        direct += xml.text();
                }
                msg.translations = forms.isEmpty() ? QStringList{ direct.trimmed().isEmpty() ? QString() : direct }
                                                   : forms;
            }
        } else if (xml.isEndElement() && xml.name() == QLatin1String("message")) {
            out.append(msg);
        }
    }
    if (xml.hasError())
        *error = xml.errorString();
    return out;
}

QStringList placeholders(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("%(\\d|n)"));
    QStringList out;
    for (auto it = re.globalMatch(s); it.hasNext();)
        out.append(it.next().captured(0));
    out.removeDuplicates();
    out.sort();
    return out;
}

QString tsPath() { return TestUtil::sourceDir() + QStringLiteral("/translations/qMDView_en.ts"); }

} // namespace

class TestUiLanguage : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void availableAndNames();
    void preferenceRoundTrip();
    void invalidPreferenceIsIgnored();
    void resolve();
    void installEnglishTranslates();

    void tsHasNoUnfinishedOrObsolete();
    void tsPlaceholdersMatch();
    void everyTrStringIsTranslated();

private:
    QTemporaryDir m_settingsDir;
};

void TestUiLanguage::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    TestUtil::isolateSettings(m_settingsDir.path());
}

void TestUiLanguage::availableAndNames()
{
    const QStringList codes = UiLanguage::available();
    QVERIFY(codes.contains(QStringLiteral("zh_TW")));
    QVERIFY(codes.contains(QStringLiteral("en")));
    QCOMPARE(UiLanguage::nativeName(QStringLiteral("zh_TW")), QStringLiteral("繁體中文"));
    QCOMPARE(UiLanguage::nativeName(QStringLiteral("en")), QStringLiteral("English"));
    // 每個語言（除了原始的繁中）都要有對應的 .ts
    for (const QString &code : codes) {
        if (code == QLatin1String("zh_TW"))
            continue;
        QVERIFY2(QFileInfo::exists(TestUtil::sourceDir() + QStringLiteral("/translations/qMDView_%1.ts").arg(code)),
                 qUtf8Printable(code));
    }
}

void TestUiLanguage::preferenceRoundTrip()
{
    UiLanguage::setPreference(QStringLiteral("en"));
    QCOMPARE(UiLanguage::preference(), QStringLiteral("en"));
    UiLanguage::setPreference(QString()); // 跟隨系統
    QCOMPARE(UiLanguage::preference(), QString());
    QVERIFY(!QSettings().contains(QStringLiteral("ui/language")));
}

void TestUiLanguage::invalidPreferenceIsIgnored()
{
    QSettings().setValue(QStringLiteral("ui/language"), QStringLiteral("klingon"));
    QCOMPARE(UiLanguage::preference(), QString());
    QSettings().remove(QStringLiteral("ui/language"));
}

void TestUiLanguage::resolve()
{
    QCOMPARE(UiLanguage::resolve(QStringLiteral("en")), QStringLiteral("en"));
    QCOMPARE(UiLanguage::resolve(QStringLiteral("zh_TW")), QStringLiteral("zh_TW"));
    // 跟隨系統：結果一定是支援的語言之一（實際值依這台電腦的語系而定）
    QVERIFY(UiLanguage::available().contains(UiLanguage::resolve(QString())));
    QVERIFY(UiLanguage::available().contains(UiLanguage::resolve(QStringLiteral("xx"))));
}

void TestUiLanguage::installEnglishTranslates()
{
    UiLanguage::install(QStringLiteral("en"));
    QCOMPARE(UiLanguage::current(), QStringLiteral("en"));
    QCOMPARE(QCoreApplication::translate("MainWindow", "關閉分頁"), QStringLiteral("Close Tab"));
}

void TestUiLanguage::tsHasNoUnfinishedOrObsolete()
{
    QString error;
    const QList<TsMessage> msgs = parseTs(tsPath(), &error);
    QVERIFY2(error.isEmpty(), qUtf8Printable(error));
    QVERIFY(msgs.size() > 50);
    QStringList bad;
    for (const TsMessage &m : msgs) {
        if (m.obsolete)
            bad << QStringLiteral("[已不使用] %1: %2").arg(m.context, m.source);
        else if (m.unfinished || m.translations.isEmpty() || m.translations.first().isEmpty())
            bad << QStringLiteral("[未翻譯] %1: %2").arg(m.context, m.source);
    }
    QVERIFY2(bad.isEmpty(), qUtf8Printable(bad.join(QLatin1Char('\n'))));
}

void TestUiLanguage::tsPlaceholdersMatch()
{
    QString error;
    const QList<TsMessage> msgs = parseTs(tsPath(), &error);
    QStringList bad;
    for (const TsMessage &m : msgs) {
        if (m.obsolete)
            continue;
        const QStringList want = placeholders(m.source);
        for (const QString &t : m.translations) {
            QStringList got = placeholders(t);
            // 英文單數形式可以省略 %n（例如 "One match"），其他參數必須一致
            if (want.contains(QStringLiteral("%n")) && !got.contains(QStringLiteral("%n"))) {
                got.append(QStringLiteral("%n"));
                got.sort();
            }
            if (got != want)
                bad << QStringLiteral("%1: 「%2」→「%3」").arg(m.context, m.source, t);
        }
    }
    QVERIFY2(bad.isEmpty(), qUtf8Printable(bad.join(QLatin1Char('\n'))));
}

// 在暫存資料夾複製一份 .ts，用 lupdate 重新掃描 src/：若有 tr() 字串還沒放進 .ts（新增功能後
// 忘了更新翻譯），lupdate 會把它加成 unfinished。原本的 .ts 不會被修改。
void TestUiLanguage::everyTrStringIsTranslated()
{
    const QString lupdate = QStringLiteral(QMDVIEW_LUPDATE);
    if (!QFileInfo::exists(lupdate))
        QSKIP(qUtf8Printable(QStringLiteral("找不到 lupdate：%1").arg(lupdate)));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString copy = tmp.filePath(QStringLiteral("check.ts"));
    QVERIFY(QFile::copy(tsPath(), copy));
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);

    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(lupdate, { TestUtil::sourceDir() + QStringLiteral("/src"), QStringLiteral("-no-obsolete"),
                       QStringLiteral("-locations"), QStringLiteral("none"),
                       QStringLiteral("-ts"), copy });
    QVERIFY2(p.waitForFinished(60000), "lupdate timeout");
    QVERIFY2(p.exitCode() == 0, p.readAll().constData());

    QString error;
    const QList<TsMessage> msgs = parseTs(copy, &error);
    QVERIFY2(error.isEmpty(), qUtf8Printable(error));
    QStringList missing;
    for (const TsMessage &m : msgs)
        if (m.unfinished || m.translations.isEmpty() || m.translations.first().isEmpty())
            missing << QStringLiteral("%1: %2").arg(m.context, m.source);
    QVERIFY2(missing.isEmpty(),
             qUtf8Printable(QStringLiteral("以下字串沒有英文翻譯（建置 update_translations 後用 Qt Linguist 補上）：\n")
                        + missing.join(QLatin1Char('\n'))));
}

QTEST_GUILESS_MAIN(TestUiLanguage)
#include "tst_uilanguage.moc"
