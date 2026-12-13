#include "simulatorwindow.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QSettings>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("LockerSimulator"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    // 读取 exe 同目录下的 simulator.ini，便于一键演示与自动化联调
    const QString iniPath = QDir(QCoreApplication::applicationDirPath())
                                .filePath(QStringLiteral("simulator.ini"));
    QSettings settings(iniPath, QSettings::IniFormat);

    const QString host = settings.value(QStringLiteral("server/host"), QStringLiteral("127.0.0.1")).toString();
    const int port = settings.value(QStringLiteral("server/port"), 9100).toInt();
    const bool autoConnect = settings.value(QStringLiteral("server/autoConnect"), false).toBool();

    SimulatorWindow window;
    window.setServer(host, static_cast<quint16>(port));
    window.show();

    if (autoConnect) {
        QTimer::singleShot(400, &window, [&window]() { window.connectAllNow(); });
    }

    return app.exec();
}
