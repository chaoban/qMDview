// M1 TextFileIO：讀檔時的編碼／BOM／換行偵測，存檔時原樣保留
#include "testutil.h"
#include "textfileio.h"

#include <QTest>

class TestTextFileIO : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }

    void readDetectsFormat_data();
    void readDetectsFormat();
    void roundTripIsByteExact_data();
    void roundTripIsByteExact();
    void invalidUtf8FallsBackToSystem();
    void missingFileReportsError();
    void unencodableCharacterIsReported();
    void writeFailureKeepsOriginal();
    void displayName();

private:
    QString path(const QString &name) const { return m_dir.filePath(name); }
    QTemporaryDir m_dir;
};

void TestTextFileIO::readDetectsFormat_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<int>("encoding");
    QTest::addColumn<bool>("bom");
    QTest::addColumn<bool>("crlf");
    QTest::addColumn<QString>("text");

    const QString zh = QStringLiteral("# 標題\n內文 abc\n");
    QTest::newRow("utf8")      << zh.toUtf8() << int(QStringConverter::Utf8) << false << false << zh;
    QTest::newRow("utf8-bom")  << QByteArray("\xEF\xBB\xBF") + zh.toUtf8()
                               << int(QStringConverter::Utf8) << true << false << zh;
    QTest::newRow("utf8-crlf") << QString(zh).replace(QLatin1String("\n"), QLatin1String("\r\n")).toUtf8()
                               << int(QStringConverter::Utf8) << false << true << zh;

    QStringEncoder le(QStringConverter::Utf16LE);
    QStringEncoder be(QStringConverter::Utf16BE);
    QTest::newRow("utf16le-bom") << QByteArray("\xFF\xFE") + QByteArray(le(zh))
                                 << int(QStringConverter::Utf16LE) << true << false << zh;
    QTest::newRow("utf16be-bom") << QByteArray("\xFE\xFF") + QByteArray(be(zh))
                                 << int(QStringConverter::Utf16BE) << true << false << zh;
    QTest::newRow("empty") << QByteArray() << int(QStringConverter::Utf8) << false << false << QString();
}

void TestTextFileIO::readDetectsFormat()
{
    QFETCH(QByteArray, bytes);
    QFETCH(int, encoding);
    QFETCH(bool, bom);
    QFETCH(bool, crlf);
    QFETCH(QString, text);

    const QString p = path(QStringLiteral("detect.md"));
    QVERIFY(TestUtil::writeBytes(p, bytes));
    const TextFileContent c = TextFileIO::read(p);
    QVERIFY2(c.ok, qUtf8Printable(c.error));
    QCOMPARE(int(c.format.encoding), encoding);
    QCOMPARE(c.format.bom, bom);
    QCOMPARE(c.format.crlf, crlf);
    QCOMPARE(c.text, text);
    QVERIFY(!c.text.contains(QLatin1Char('\r'))); // 編輯器內一律 \n
}

void TestTextFileIO::roundTripIsByteExact_data()
{
    readDetectsFormat_data();
}

// 開檔 → 不修改直接存檔：位元組必須完全相同（不能偷改使用者檔案的編碼或換行）
void TestTextFileIO::roundTripIsByteExact()
{
    QFETCH(QByteArray, bytes);
    const QString p = path(QStringLiteral("roundtrip.md"));
    QVERIFY(TestUtil::writeBytes(p, bytes));
    const TextFileContent c = TextFileIO::read(p);
    QVERIFY(c.ok);

    const QString out = path(QStringLiteral("roundtrip-out.md"));
    QString error;
    QVERIFY2(TextFileIO::write(out, c.text, c.format, &error), qUtf8Printable(error));
    QCOMPARE(TestUtil::readBytes(out), bytes);
}

void TestTextFileIO::invalidUtf8FallsBackToSystem()
{
    // Big5「中文」= A4 A4 A4 E5，不是合法 UTF-8
    const QString p = path(QStringLiteral("big5.md"));
    QVERIFY(TestUtil::writeBytes(p, QByteArray("\xA4\xA4\xA4\xE5\r\n")));
    const TextFileContent c = TextFileIO::read(p);
    QVERIFY(c.ok);
    QCOMPARE(int(c.format.encoding), int(QStringConverter::System));
    QVERIFY(c.format.crlf);
#ifdef Q_OS_WIN
    // 繁中 Windows（CP950）才會解成「中文」；其他語系的 Windows 結果不同，只在 CP950 檢查
    if (QStringDecoder(QStringConverter::System)(QByteArray("\xA4\xA4")) == QStringLiteral("中"))
        QCOMPARE(c.text, QStringLiteral("中文\n"));
#endif
}

void TestTextFileIO::missingFileReportsError()
{
    const TextFileContent c = TextFileIO::read(path(QStringLiteral("no-such-file.md")));
    QVERIFY(!c.ok);
    QVERIFY(!c.error.isEmpty());
}

void TestTextFileIO::unencodableCharacterIsReported()
{
    TextFormat latin1;
    latin1.encoding = QStringConverter::Latin1;
    const QString p = path(QStringLiteral("latin1.md"));
    QVERIFY(TestUtil::writeBytes(p, QByteArray("original")));

    QString error;
    bool unencodable = false;
    QVERIFY(!TextFileIO::write(p, QStringLiteral("中文"), latin1, &error, &unencodable));
    QVERIFY(unencodable);
    QVERIFY(!error.isEmpty());
    QCOMPARE(TestUtil::readBytes(p), QByteArray("original")); // 原檔不可被破壞
}

void TestTextFileIO::writeFailureKeepsOriginal()
{
    // 目標資料夾不存在：寫入失敗、回傳錯誤訊息、不當機
    QString error;
    bool unencodable = true;
    QVERIFY(!TextFileIO::write(path(QStringLiteral("missing-dir/x.md")), QStringLiteral("x"),
                               TextFormat(), &error, &unencodable));
    QVERIFY(!unencodable);
    QVERIFY(!error.isEmpty());
}

void TestTextFileIO::displayName()
{
    TextFormat f;
    QCOMPARE(f.displayName(), QStringLiteral("UTF-8 · LF"));
    f.bom = true;
    f.crlf = true;
    QCOMPARE(f.displayName(), QStringLiteral("UTF-8 BOM · CRLF"));
    f.encoding = QStringConverter::Utf16LE;
    QCOMPARE(f.displayName(), QStringLiteral("UTF-16 LE BOM · CRLF"));
    f = TextFormat();
    f.encoding = QStringConverter::System;
    QVERIFY(f.displayName().endsWith(QStringLiteral(" · LF")));
}

QTEST_GUILESS_MAIN(TestTextFileIO)
#include "tst_textfileio.moc"
