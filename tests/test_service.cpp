#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "core/database.h"
#include "core/lockerservice.h"
#include "core/protocol.h"

// 业务层集成测试：不启动界面与真实 socket，
// 直接把协议帧喂给 LockerService，验证状态机、取件校验、命令应答与超时、心跳离线。
class TestService : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    Database *m_db = nullptr;
    LockerService *m_service = nullptr;
    QVector<QByteArray> m_sentFrames;

    void registerDevice(const QString &id, int doors, const QString &model = QStringLiteral("SL-24A"))
    {
        const QByteArray frame = proto::buildRegister(id, model, QStringLiteral("9A201 门口 1 号柜"), doors, 1);
        m_service->onDeviceConnected(id, QStringLiteral("127.0.0.1:50000"));
        m_service->onMessageReceived(proto::parse(frame));
        QJsonArray arr;
        for (int i = 1; i <= doors; ++i) {
            QJsonObject o;
            o.insert(QStringLiteral("no"), i);
            o.insert(QStringLiteral("state"), QString::fromLatin1(proto::door::Idle));
            arr.append(o);
        }
        m_service->onMessageReceived(proto::parse(proto::buildStatusReport(id, arr, 2)));
    }

    int eventCount(const QString &type) const
    {
        int n = 0;
        for (const EventRecord &e : m_db->loadEvents(500)) {
            if (e.type == type)
                ++n;
        }
        return n;
    }

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        const QString path = m_dir.filePath(QStringLiteral("case_%1.db")
                                                .arg(QString::number(QDateTime::currentMSecsSinceEpoch())));
        m_db = new Database;
        QString err;
        QVERIFY2(m_db->open(path, &err), qPrintable(err));
        m_service = new LockerService(m_db);
        m_sentFrames.clear();
        connect(m_service, &LockerService::sendFrameRequested, this,
                [this](const QString &, const QByteArray &frame) { m_sentFrames.append(frame); });
    }

    void cleanup()
    {
        delete m_service;
        m_service = nullptr;
        m_db->close();
        delete m_db;
        m_db = nullptr;
    }

    // 注册与存件：设备上线、格口建成、存件占用并生成取件码
    void registerAndStore()
    {
        registerDevice(QStringLiteral("LOCKER-01"), 6);
        QCOMPARE(m_service->onlineDeviceCount(), 1);
        QCOMPARE(m_service->totalDoorCount(), 6);
        QCOMPARE(m_service->doors(QStringLiteral("LOCKER-01")).size(), 6);

        QString code;
        QString error;
        QVERIFY2(m_service->storeParcel(QStringLiteral("LOCKER-01"), 1, QStringLiteral("测试包裹"), &code, &error),
                 qPrintable(error));
        QCOMPARE(code.size(), 6);
        QCOMPARE(m_service->occupiedDoorCount(), 1);

        // 重复存件必须被拒绝
        QVERIFY(!m_service->storeParcel(QStringLiteral("LOCKER-01"), 1, QString(), &code, &error));
        QVERIFY(error.contains(QStringLiteral("不可存件")));
        QCOMPARE(eventCount(QStringLiteral("parcel_in")), 1);
    }

    // 取件码校验：正确码定位格口，错误码被拒绝
    void verifyPickupCode()
    {
        registerDevice(QStringLiteral("LOCKER-01"), 6);
        QString code;
        QString error;
        QVERIFY(m_service->storeParcel(QStringLiteral("LOCKER-01"), 3, QString(), &code, &error));

        QString dev;
        int doorNo = 0;
        QVERIFY2(m_service->verifyPickupCode(code, &dev, &doorNo, &error), qPrintable(error));
        QCOMPARE(dev, QStringLiteral("LOCKER-01"));
        QCOMPARE(doorNo, 3);

        QVERIFY(!m_service->verifyPickupCode(QStringLiteral("ZZZZZZ"), &dev, &doorNo, &error));
        QVERIFY(!error.isEmpty());
    }

    // 命令应答闭环：下发 open_door → 柜机回 ok → 命令成功、格口状态转为 open
    void openDoorAckFlow()
    {
        registerDevice(QStringLiteral("LOCKER-01"), 6);
        QString code;
        QString error;
        QVERIFY(m_service->storeParcel(QStringLiteral("LOCKER-01"), 2, QString(), &code, &error));

        // 收到下行帧后异步回一条 ok 应答，模拟柜机行为
        connect(m_service, &LockerService::sendFrameRequested, this,
                [this](const QString &deviceId, const QByteArray &frame) {
                    const proto::Message cmd = proto::parse(frame);
                    if (cmd.msgType != QLatin1String(proto::type::Command))
                        return;
                    const int doorNo = cmd.payload.value(QStringLiteral("door")).toInt();
                    const QByteArray ack = proto::buildCmdAck(deviceId, 9, cmd.seq,
                                                              QString::fromLatin1(proto::cmd::OpenDoor),
                                                              doorNo, QStringLiteral("ok"),
                                                              QString(), QStringLiteral("开门完成"));
                    QTimer::singleShot(0, this, [this, ack]() {
                        m_service->onMessageReceived(proto::parse(ack));
                    });
                });

        QVERIFY2(m_service->openDoorByCode(code, &error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(m_service->pendingCommandCount() == 0, 5000);
        QCOMPARE(m_service->doors(QStringLiteral("LOCKER-01")).at(1).state,
                 QString::fromLatin1(proto::door::Open));
        QVERIFY(eventCount(QStringLiteral("door_opened")) >= 1);
    }

    // 通信异常：命令无人应答 → 重试后判超时并产生 cmd_timeout 告警
    void commandTimeout()
    {
        registerDevice(QStringLiteral("LOCKER-01"), 6);
        QString code;
        QString error;
        QVERIFY(m_service->storeParcel(QStringLiteral("LOCKER-01"), 4, QString(), &code, &error));
        QVERIFY(m_service->openDoorByCode(code, &error));

        // 默认 3s 超时 + 1 次重试，约 7s 内应落定为 timeout
        QTRY_VERIFY_WITH_TIMEOUT(m_service->pendingCommandCount() == 0, 12000);
        QVERIFY(eventCount(QStringLiteral("cmd_timeout")) >= 1);
        const QVector<CommandRecord> cmds = m_db->recentCommands(10);
        QVERIFY(!cmds.isEmpty());
        QCOMPARE(cmds.first().status, QStringLiteral("timeout"));
    }

    // 通信异常：心跳超时判定离线
    void heartbeatOffline()
    {
        m_service->setHeartbeatTimeoutMs(400);
        registerDevice(QStringLiteral("LOCKER-01"), 4);
        QCOMPARE(m_service->onlineDeviceCount(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(m_service->onlineDeviceCount() == 0, 6000);
        QVERIFY(eventCount(QStringLiteral("device_offline")) >= 1);
    }

    // 异常输入：重复报文被识别并忽略，不重复改动业务状态
    void duplicateMessageIgnored()
    {
        registerDevice(QStringLiteral("LOCKER-01"), 4);
        const QByteArray frame = proto::buildHeartbeat(QStringLiteral("LOCKER-01"), 77, 10);
        m_service->onMessageReceived(proto::parse(frame));
        m_service->onMessageReceived(proto::parse(frame));
        QCOMPARE(eventCount(QStringLiteral("invalid_message")), 1);
    }
};

QTEST_GUILESS_MAIN(TestService)
#include "test_service.moc"
