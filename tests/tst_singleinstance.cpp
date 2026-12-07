// M8 SingleInstance：只執行一個程式，第二個程式把路徑轉交給第一個
// （管道名稱含測試執行檔路徑，不會干擾正在執行的 qMDView）
#include "testutil.h"
#include "singleinstance.h"

#include <QDataStream>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTest>

#include <atomic>
#include <thread>

namespace {

// 在另一個執行緒跑 start()：模擬「另一個程式」，主執行緒的事件迴圈才能接收連線
SingleInstance::Result startInThread(const QStringList &paths, bool forward)
{
    std::atomic<bool> done{ false };
    SingleInstance::Result result = SingleInstance::Result::Failed;
    std::thread t([&] {
        SingleInstance second;
        result = second.start(paths, forward);
        done = true;
    });
    while (!done)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    t.join();
    return result;
}

} // namespace

class TestSingleInstance : public QObject
{
    Q_OBJECT

private slots:
    void firstIsPrimary();
    void secondForwardsPaths();
    void emptyListJustActivates();
    void noForwardReportsOtherRunning();
    void afterStopNextBecomesPrimary();
    void wrongMagicIsIgnored();
};

void TestSingleInstance::firstIsPrimary()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    QVERIFY(first.isListening());
    QCOMPARE(first.start({}), SingleInstance::Result::Primary); // 重複呼叫無害
    first.stop();
    QVERIFY(!first.isListening());
}

void TestSingleInstance::secondForwardsPaths()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    QSignalSpy spy(&first, &SingleInstance::pathsReceived);

    const QStringList paths{ QStringLiteral("C:/文件/a.md"), QStringLiteral("D:/有 空白/b.markdown") };
    QCOMPARE(startInThread(paths, true), SingleInstance::Result::Forwarded);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), paths);
}

void TestSingleInstance::emptyListJustActivates()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    QSignalSpy spy(&first, &SingleInstance::pathsReceived);
    QCOMPARE(startInThread({}, true), SingleInstance::Result::Forwarded);
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(0).toStringList().isEmpty());
}

void TestSingleInstance::noForwardReportsOtherRunning()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    QSignalSpy spy(&first, &SingleInstance::pathsReceived);
    QCOMPARE(startInThread({ QStringLiteral("x.md") }, false), SingleInstance::Result::OtherRunning);
    QTest::qWait(200);
    QCOMPARE(spy.count(), 0);
}

// 「立即重新啟動」：舊視窗 stop() 之後，新程式要成為主程式，而不是把路徑交給正在關閉的視窗
void TestSingleInstance::afterStopNextBecomesPrimary()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    first.stop();
    SingleInstance second;
    QCOMPARE(second.start({}), SingleInstance::Result::Primary);
}

void TestSingleInstance::wrongMagicIsIgnored()
{
    SingleInstance first;
    QCOMPARE(first.start({}), SingleInstance::Result::Primary);
    QSignalSpy spy(&first, &SingleInstance::pathsReceived);

    // 用另一個 SingleInstance 取得同一個管道名稱：先讓它轉交一次，確認連得上
    QCOMPARE(startInThread({}, true), SingleInstance::Result::Forwarded);
    QTRY_COMPARE(spy.count(), 1);
    spy.clear();

    // 名稱是私有的；直接從 QLocalServer 找出來
    QLocalServer *server = first.findChild<QLocalServer *>();
    QVERIFY(server);
    std::atomic<bool> done{ false };
    std::thread t([&, name = server->fullServerName()] {
        QLocalSocket s;
        s.connectToServer(name);
        if (s.waitForConnected(1000)) {
            QByteArray payload;
            QDataStream out(&payload, QIODevice::WriteOnly);
            out.setVersion(QDataStream::Qt_6_2);
            out << quint32(0xDEADBEEF) << QStringList{ QStringLiteral("evil.md") };
            s.write(payload);
            s.waitForBytesWritten(1000);
            s.waitForDisconnected(1000);
        }
        done = true;
    });
    while (!done)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    t.join();
    QTest::qWait(200);
    QCOMPARE(spy.count(), 0);
}

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "tst_singleinstance.moc"
