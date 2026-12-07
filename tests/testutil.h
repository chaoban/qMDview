#pragma once
// 測試共用的小工具：暫存檔、QSettings 隔離、自動回答對話框

#include <QAbstractButton>
#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

namespace TestUtil {

inline QString sourceDir() { return QStringLiteral(QMDVIEW_SOURCE_DIR); }

inline bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

inline bool writeUtf8(const QString &path, const QString &text)
{
    return writeBytes(path, text.toUtf8());
}

inline QByteArray readBytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// 讓 QSettings 寫到暫存資料夾的 INI 檔，絕不碰到使用者真正的設定
// （Windows 正式程式的設定在登錄 HKCU\Software\SAISAI.Dev\qMDView）
inline void isolateSettings(const QString &dir)
{
    QCoreApplication::setOrganizationName(QStringLiteral("SAISAI.Dev.Tests"));
    QCoreApplication::setApplicationName(QStringLiteral("qMDViewTests"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir);
    QSettings().clear();
}

// 下一個跳出的 QMessageBox 自動按指定按鈕（在 exec() 之前呼叫）。
// 回傳的指標指向一個旗標：對話框真的出現並被按下時為 true。
inline std::shared_ptr<bool> answerNextMessageBox(QMessageBox::StandardButton button,
                                                  int timeoutMs = 5000)
{
    auto answered = std::make_shared<bool>(false);
    auto *timer = new QTimer(qApp);
    auto elapsed = std::make_shared<int>(0);
    timer->setInterval(20);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, button, answered, elapsed, timeoutMs] {
        *elapsed += 20;
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            if (QAbstractButton *b = box->button(button)) {
                *answered = true;
                timer->stop();
                timer->deleteLater();
                b->click();
                return;
            }
        }
        if (*elapsed > timeoutMs) {
            timer->stop();
            timer->deleteLater();
        }
    });
    timer->start();
    return answered;
}

} // namespace TestUtil
