#include <QtTest>

#include "core/protocol.h"

// 协议层单元测试：覆盖正常解析、字段缺失、类型错误、未知类型、
// 非法 JSON、空报文与报文构造往返一致性。
class TestProtocol : public QObject
{
    Q_OBJECT

private slots:
    void validRegisterMessage();
    void missingDeviceId();
    void emptyDeviceId();
    void unknownMessageType();
    void wrongFieldType();
    void malformedJson();
    void emptyFrame();
    void payloadNotObject();
    void openDoorRoundTrip();
    void doorStateTextMapping();
    void eventLevelMapping();
};

void TestProtocol::validRegisterMessage()
{
    const QByteArray frame =
        R"({"device_id":"LOCKER-01","msg_type":"register","timestamp":1700000000000,"seq":1,)"
        R"("payload":{"model":"SL-24A","location":"9A201","door_count":24}})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY2(msg.valid, qPrintable(msg.error));
    QCOMPARE(msg.deviceId, QStringLiteral("LOCKER-01"));
    QCOMPARE(msg.msgType, QStringLiteral("register"));
    QCOMPARE(msg.seq, qint64(1));
    QCOMPARE(msg.payload.value(QStringLiteral("door_count")).toInt(), 24);
}

void TestProtocol::missingDeviceId()
{
    const QByteArray frame =
        R"({"msg_type":"heartbeat","timestamp":1700000000000,"seq":2,"payload":{}})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("device_id")));
}

void TestProtocol::emptyDeviceId()
{
    const QByteArray frame =
        R"({"device_id":"  ","msg_type":"heartbeat","timestamp":1700000000000,"seq":2})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("device_id")));
}

void TestProtocol::unknownMessageType()
{
    const QByteArray frame =
        R"({"device_id":"LOCKER-01","msg_type":"reboot","timestamp":1700000000000,"seq":3})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("未知消息类型")));
}

void TestProtocol::wrongFieldType()
{
    const QByteArray frame =
        R"({"device_id":"LOCKER-01","msg_type":"heartbeat","timestamp":1700000000000,"seq":"abc"})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("seq")));
}

void TestProtocol::malformedJson()
{
    const QByteArray frame = R"({"device_id":"LOCKER-01","msg_type":)";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("JSON")));
}

void TestProtocol::emptyFrame()
{
    const proto::Message msg = proto::parse(QByteArray("   "));
    QVERIFY(!msg.valid);
    QCOMPARE(msg.error, QStringLiteral("空报文"));
}

void TestProtocol::payloadNotObject()
{
    const QByteArray frame =
        R"({"device_id":"LOCKER-01","msg_type":"heartbeat","timestamp":1700000000000,"seq":4,)"
        R"("payload":"oops"})";
    const proto::Message msg = proto::parse(frame);
    QVERIFY(!msg.valid);
    QVERIFY(msg.error.contains(QStringLiteral("payload")));
}

void TestProtocol::openDoorRoundTrip()
{
    const QByteArray frame = proto::buildOpenDoor(QStringLiteral("LOCKER-02"), 101, 7,
                                                  QStringLiteral("7K3M9P"), 5000);
    QVERIFY(frame.endsWith('\n'));

    const proto::Message msg = proto::parse(frame);
    QVERIFY2(msg.valid, qPrintable(msg.error));
    QCOMPARE(msg.deviceId, QStringLiteral("LOCKER-02"));
    QCOMPARE(msg.msgType, QStringLiteral("cmd"));
    QCOMPARE(msg.seq, qint64(101));
    QCOMPARE(msg.payload.value(QStringLiteral("command")).toString(), QStringLiteral("open_door"));
    QCOMPARE(msg.payload.value(QStringLiteral("door")).toInt(), 7);
    QCOMPARE(msg.payload.value(QStringLiteral("parcel_code")).toString(), QStringLiteral("7K3M9P"));
}

void TestProtocol::doorStateTextMapping()
{
    QCOMPARE(proto::doorStateText(QStringLiteral("idle")), QStringLiteral("空闲"));
    QCOMPARE(proto::doorStateText(QStringLiteral("occupied")), QStringLiteral("占用"));
    QCOMPARE(proto::doorStateText(QStringLiteral("open")), QStringLiteral("开启中"));
    QCOMPARE(proto::doorStateText(QStringLiteral("fault")), QStringLiteral("故障"));
}

void TestProtocol::eventLevelMapping()
{
    QCOMPARE(proto::eventLevel(QStringLiteral("device_offline")), QStringLiteral("critical"));
    QCOMPARE(proto::eventLevel(QStringLiteral("cmd_timeout")), QStringLiteral("warning"));
    QCOMPARE(proto::eventLevel(QStringLiteral("door_opened")), QStringLiteral("info"));
}

QTEST_APPLESS_MAIN(TestProtocol)

#include "test_protocol.moc"
