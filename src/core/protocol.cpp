#include "protocol.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>

namespace proto {

namespace {

const QSet<QString> &knownTypes()
{
    static const QSet<QString> types{
        QString::fromLatin1(type::Register),
        QString::fromLatin1(type::Heartbeat),
        QString::fromLatin1(type::StatusReport),
        QString::fromLatin1(type::DoorEvent),
        QString::fromLatin1(type::CmdAck),
        QString::fromLatin1(type::Command),
    };
    return types;
}

bool isKnownType(const QString &t)
{
    return knownTypes().contains(t);
}

QJsonObject envelope(const QString &deviceId, const QString &msgType, qint64 seq)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("device_id"), deviceId);
    obj.insert(QStringLiteral("msg_type"), msgType);
    obj.insert(QStringLiteral("timestamp"), static_cast<double>(QDateTime::currentMSecsSinceEpoch()));
    obj.insert(QStringLiteral("seq"), static_cast<double>(seq));
    return obj;
}

} // namespace

QByteArray pack(const QJsonObject &obj)
{
    QByteArray data = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    data.append('\n');
    return data;
}

ValidationResult validate(const QJsonObject &obj)
{
    ValidationResult r;

    // device_id：非空字符串
    const QJsonValue deviceId = obj.value(QStringLiteral("device_id"));
    if (deviceId.isUndefined() || deviceId.isNull()) {
        r.errors << QStringLiteral("缺少必填字段 device_id");
    } else if (!deviceId.isString()) {
        r.errors << QStringLiteral("device_id 类型错误，应为字符串");
    } else if (deviceId.toString().trimmed().isEmpty()) {
        r.errors << QStringLiteral("device_id 不能为空");
    } else if (deviceId.toString().size() > 64) {
        r.errors << QStringLiteral("device_id 长度超过 64");
    }

    // msg_type：必须属于已知类型
    const QJsonValue msgType = obj.value(QStringLiteral("msg_type"));
    if (msgType.isUndefined() || msgType.isNull()) {
        r.errors << QStringLiteral("缺少必填字段 msg_type");
    } else if (!msgType.isString()) {
        r.errors << QStringLiteral("msg_type 类型错误，应为字符串");
    } else if (!isKnownType(msgType.toString())) {
        r.errors << QStringLiteral("未知消息类型 %1").arg(msgType.toString());
    }

    // seq：非负整数
    const QJsonValue seq = obj.value(QStringLiteral("seq"));
    if (seq.isUndefined() || seq.isNull()) {
        r.errors << QStringLiteral("缺少必填字段 seq");
    } else if (!seq.isDouble()) {
        r.errors << QStringLiteral("seq 类型错误，应为数值");
    } else if (seq.toDouble() < 0) {
        r.errors << QStringLiteral("seq 不能为负数");
    }

    // timestamp：必须为正数（毫秒）
    const QJsonValue ts = obj.value(QStringLiteral("timestamp"));
    if (ts.isUndefined() || ts.isNull()) {
        r.errors << QStringLiteral("缺少必填字段 timestamp");
    } else if (!ts.isDouble()) {
        r.errors << QStringLiteral("timestamp 类型错误，应为数值");
    } else if (ts.toDouble() <= 0) {
        r.errors << QStringLiteral("timestamp 不合法");
    }

    // payload：若存在必须是对象
    const QJsonValue payload = obj.value(QStringLiteral("payload"));
    if (!payload.isUndefined() && !payload.isNull() && !payload.isObject()) {
        r.errors << QStringLiteral("payload 类型错误，应为 JSON 对象");
    }

    r.ok = r.errors.isEmpty();
    return r;
}

Message parse(const QByteArray &frame)
{
    Message m;
    m.raw = frame;

    const QByteArray trimmed = frame.trimmed();
    if (trimmed.isEmpty()) {
        m.error = QStringLiteral("空报文");
        return m;
    }

    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &perr);
    if (perr.error != QJsonParseError::NoError) {
        m.error = QStringLiteral("JSON 解析失败：%1（偏移 %2）")
                      .arg(perr.errorString())
                      .arg(perr.offset);
        return m;
    }
    if (!doc.isObject()) {
        m.error = QStringLiteral("报文根节点不是 JSON 对象");
        return m;
    }

    const QJsonObject obj = doc.object();
    const ValidationResult vr = validate(obj);
    if (!vr.ok) {
        m.error = QStringLiteral("字段校验失败：%1").arg(vr.summary());
        return m;
    }

    m.valid = true;
    m.deviceId = obj.value(QStringLiteral("device_id")).toString();
    m.msgType = obj.value(QStringLiteral("msg_type")).toString();
    m.seq = static_cast<qint64>(obj.value(QStringLiteral("seq")).toDouble());
    m.timestampMs = static_cast<qint64>(obj.value(QStringLiteral("timestamp")).toDouble());
    m.payload = obj.value(QStringLiteral("payload")).toObject();
    return m;
}

QByteArray buildRegister(const QString &deviceId, const QString &model,
                         const QString &location, int doorCount, qint64 seq)
{
    QJsonObject obj = envelope(deviceId, type::Register, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("model"), model);
    payload.insert(QStringLiteral("location"), location);
    payload.insert(QStringLiteral("door_count"), doorCount);
    payload.insert(QStringLiteral("firmware"), QStringLiteral("sim-1.0.0"));
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildHeartbeat(const QString &deviceId, qint64 seq, int uptimeSec)
{
    QJsonObject obj = envelope(deviceId, type::Heartbeat, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("uptime"), uptimeSec);
    payload.insert(QStringLiteral("temperature"), 36.5);
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildStatusReport(const QString &deviceId, const QJsonArray &doors, qint64 seq)
{
    QJsonObject obj = envelope(deviceId, type::StatusReport, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("doors"), doors);
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildDoorEvent(const QString &deviceId, int doorNo, const QString &state,
                          qint64 seq, const QString &reason)
{
    QJsonObject obj = envelope(deviceId, type::DoorEvent, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("door"), doorNo);
    payload.insert(QStringLiteral("state"), state);
    if (!reason.isEmpty()) {
        payload.insert(QStringLiteral("reason"), reason);
    }
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildCmdAck(const QString &deviceId, qint64 seq, qint64 cmdSeq,
                       const QString &command, int doorNo,
                       const QString &result, const QString &code,
                       const QString &message)
{
    QJsonObject obj = envelope(deviceId, type::CmdAck, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("cmd_seq"), static_cast<double>(cmdSeq));
    payload.insert(QStringLiteral("command"), command);
    payload.insert(QStringLiteral("door"), doorNo);
    payload.insert(QStringLiteral("result"), result);
    payload.insert(QStringLiteral("code"), code);
    if (!message.isEmpty()) {
        payload.insert(QStringLiteral("message"), message);
    }
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildOpenDoor(const QString &deviceId, qint64 seq, int doorNo,
                         const QString &parcelCode, int timeoutMs)
{
    QJsonObject obj = envelope(deviceId, type::Command, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("command"), cmd::OpenDoor);
    payload.insert(QStringLiteral("door"), doorNo);
    payload.insert(QStringLiteral("parcel_code"), parcelCode);
    payload.insert(QStringLiteral("timeout_ms"), timeoutMs);
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QByteArray buildSyncStatus(const QString &deviceId, qint64 seq)
{
    QJsonObject obj = envelope(deviceId, type::Command, seq);
    QJsonObject payload;
    payload.insert(QStringLiteral("command"), cmd::SyncStatus);
    obj.insert(QStringLiteral("payload"), payload);
    return pack(obj);
}

QString doorStateText(const QString &state)
{
    if (state == QLatin1String(door::Idle))
        return QStringLiteral("空闲");
    if (state == QLatin1String(door::Occupied))
        return QStringLiteral("占用");
    if (state == QLatin1String(door::Open))
        return QStringLiteral("开启中");
    if (state == QLatin1String(door::Fault))
        return QStringLiteral("故障");
    return state;
}

QString eventLevel(const QString &eventType)
{
    if (eventType == QLatin1String("device_offline")
        || eventType == QLatin1String("door_jammed")
        || eventType == QLatin1String("door_timeout")) {
        return QStringLiteral("critical");
    }
    if (eventType == QLatin1String("cmd_timeout")
        || eventType == QLatin1String("cmd_failed")
        || eventType == QLatin1String("invalid_message")
        || eventType == QLatin1String("door_not_closed")) {
        return QStringLiteral("warning");
    }
    return QStringLiteral("info");
}

QString currentTimestampString()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

} // namespace proto
