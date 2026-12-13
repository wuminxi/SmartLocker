#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>
#include <memory>

#include "core/lockerservice.h"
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
    // 截图期间放宽心跳超时，避免机器偶发卡顿把柜机误判为离线，污染证据图
    if (win.service())
        win.service()->setHeartbeatTimeoutMs(600000);

    SimulatorWindow sim;
    sim.show();
    sim.setServer(QStringLiteral("127.0.0.1"), 9100);

    // 第三台"柜机"：直接用协议帧接入，制造部分格口已占用的状态
    QTimer::singleShot(700, &sim, [&sim]() { sim.connectAllNow(); });

    auto *ghost = new QTcpSocket(&app);
    auto ghostSeq = std::make_shared<qint64>(2);
    QObject::connect(ghost, &QTcpSocket::connected, ghost, [ghost, ghostSeq]() {
        ghost->write(proto::buildRegister(QStringLiteral("LOCKER-03"), QStringLiteral("SL-12A"),
                                          QStringLiteral("9A202 走廊"), 12, 1));
        QJsonArray doors;
        for (int i = 1; i <= 12; ++i) {
            QJsonObject o;
            o.insert(QStringLiteral("no"), i);
            o.insert(QStringLiteral("state"), QString::fromLatin1(proto::door::Idle));
            doors.append(o);
        }
        ghost->write(proto::buildStatusReport(QStringLiteral("LOCKER-03"), doors, *ghostSeq));
    });
    QObject::connect(ghost, &QTcpSocket::readyRead, ghost, [ghost]() {
        while (ghost->canReadLine())
            ghost->readLine();
    });
    QTimer::singleShot(900, ghost, [ghost]() { ghost->connectToHost(QStringLiteral("127.0.0.1"), 9100); });
    // 定心跳，避免截图过程中被判定为离线
    auto *ghostBeat = new QTimer(&app);
    ghostBeat->setInterval(4000);
    QObject::connect(ghostBeat, &QTimer::timeout, ghost, [ghost, ghostSeq]() {
        if (ghost->state() != QAbstractSocket::ConnectedState)
            return;
        *ghostSeq += 1;
        ghost->write(proto::buildHeartbeat(QStringLiteral("LOCKER-03"), *ghostSeq, 12));
    });
    ghostBeat->start();

    // 第一步：给 LOCKER-02 登记 1 个包裹并走一次完整取件流程，生成「命令下发记录」证据
    auto *demoTimer = new QTimer(&app);
    demoTimer->setInterval(400);
    QObject::connect(demoTimer, &QTimer::timeout, &win, [&win, demoTimer]() {
        LockerService *svc = win.service();
        if (!svc || svc->deviceIndex(QStringLiteral("LOCKER-02")) < 0)
            return;
        QString code;
        if (!svc->storeParcel(QStringLiteral("LOCKER-02"), 2, QStringLiteral("样例包裹"), &code,
                              nullptr))
            return;
        demoTimer->stop();
        QTimer::singleShot(500, &win, [&win, code]() { win.runPickupDemo(code); });
    });
    demoTimer->start();

    // 第二步：给 LOCKER-03 登记 4 个待取件包裹（该柜机不会回传状态报告，数据稳定保留）
    auto *seedTimer = new QTimer(&app);
    seedTimer->setInterval(400);
    QObject::connect(seedTimer, &QTimer::timeout, &win, [&win, seedTimer]() {
        LockerService *svc = win.service();
        if (!svc || svc->deviceIndex(QStringLiteral("LOCKER-03")) < 0)
            return;
        if (svc->doors(QStringLiteral("LOCKER-03")).isEmpty())
            return;
        bool allOk = true;
        for (int doorNo : {2, 5, 8, 11}) {
            allOk = svc->storeParcel(QStringLiteral("LOCKER-03"), doorNo,
                                     QStringLiteral("样例包裹"), nullptr, nullptr)
                    && allOk;
        }
        if (allOk)
            seedTimer->stop();
    });
    QTimer::singleShot(3200, seedTimer, [seedTimer]() { seedTimer->start(); });

    QTimer::singleShot(8000, &app, [&]() {
        const QStringList shots = win.exportPageShots(outDir);
        sim.grab().save(QDir(outDir).filePath(QStringLiteral("07-柜机模拟器.png")), "PNG");
        for (const QString &s : shots)
            qInfo() << "saved" << s;
        app.quit();
    });

    return app.exec();
}
