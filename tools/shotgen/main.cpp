#include <QApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

#include "core/protocol.h"
#include "simulatorwindow.h"
#include "ui/mainwindow.h"

// 证据图生成器：以离屏方式启动真实界面，通过真实 TCP 协议接入模拟柜机，
// 然后逐页导出窗口截图。仅用于生成课程设计报告中的界面证据图。
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SmartLockerShotGen"));

    const QString outDir = argc > 1 ? QString::fromLocal8Bit(argv[1])
                                    : QStringLiteral("D:/SmartLocker/docs/images");

    MainWindow win;
    win.resize(1360, 820);
    win.show();

    SimulatorWindow sim;
    sim.show();
    sim.setServer(QStringLiteral("127.0.0.1"), 9100);

    // 第三台"柜机"：直接用协议帧接入，制造部分格口已占用的状态
    QTimer::singleShot(700, &sim, [&sim]() { sim.connectAllNow(); });

    auto *ghost = new QTcpSocket(&app);
    QObject::connect(ghost, &QTcpSocket::connected, ghost, [ghost]() {
        ghost->write(proto::buildRegister(QStringLiteral("LOCKER-03"), QStringLiteral("SL-12A"),
                                          QStringLiteral("9A202 走廊"), 12, 1));
        QJsonArray doors;
        for (int i = 1; i <= 12; ++i) {
            QJsonObject o;
            o.insert(QStringLiteral("no"), i);
            o.insert(QStringLiteral("state"), QString::fromLatin1(
                                                  (i == 2 || i == 5 || i == 8 || i == 11)
                                                      ? proto::door::Occupied
                                                      : proto::door::Idle));
            doors.append(o);
        }
        ghost->write(proto::buildStatusReport(QStringLiteral("LOCKER-03"), doors, 2));
    });
    QTimer::singleShot(900, ghost, [ghost]() { ghost->connectToHost(QStringLiteral("127.0.0.1"), 9100); });

    QTimer::singleShot(3200, &app, [&]() {
        const QStringList shots = win.exportPageShots(outDir);
        sim.grab().save(QDir(outDir).filePath(QStringLiteral("07-柜机模拟器.png")), "PNG");
        for (const QString &s : shots)
            qInfo() << "saved" << s;
        app.quit();
    });

    return app.exec();
}
