#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// 智能快递柜通信协议：TCP 承载，单条消息为 UTF-8 JSON，以 '\n' 分隔。
// 统一信封字段：device_id（设备标识）、msg_type（消息类型）、timestamp（毫秒时间戳）、
// seq（消息序号）、payload（业务载荷）。
namespace proto {

// ---- 消息类型 ----
namespace type {
inline constexpr char Register[]     = "register";      // 柜机→主机：注册上线
inline constexpr char Heartbeat[]    = "heartbeat";     // 柜机→主机：心跳
inline constexpr char StatusReport[] = "status_report"; // 柜机→主机：全量格口状态
inline constexpr char DoorEvent[]    = "door_event";    // 柜机→主机：单门状态变化
inline constexpr char CmdAck[]       = "cmd_ack";       // 柜机→主机：命令应答
inline constexpr char Command[]      = "cmd";           // 主机→柜机：控制命令
inline constexpr char Invalid[]      = "invalid";       // 解析失败占位
}

// ---- 格口状态 ----
namespace door {
inline constexpr char Idle[]     = "idle";     // 空闲，可存放
inline constexpr char Occupied[] = "occupied"; // 已占用，内有包裹
inline constexpr char Open[]     = "open";     // 柜门开启中
inline constexpr char Fault[]    = "fault";    // 故障，禁止操作
}

// ---- 命令名 ----
namespace cmd {
inline constexpr char OpenDoor[]   = "open_door";
inline constexpr char SyncStatus[] = "sync_status";
inline constexpr char SelfCheck[]  = "self_check";
}

struct Message
{
    bool valid = false;
    QString error;          // 校验失败原因
    QByteArray raw;         // 原始报文（用于通信日志留证）
    QString deviceId;
    QString msgType;
    qint64 seq = 0;
    qint64 timestampMs = 0;
    QJsonObject payload;
};

struct ValidationResult
{
    bool ok = false;
    QStringList errors;

    QString summary() const { return errors.join(QStringLiteral("; ")); }
};

// 逐字段校验信封结构：缺失、类型错误、未知消息类型均视为非法
ValidationResult validate(const QJsonObject &obj);

// 解析一帧（不含分隔符的 JSON），失败时 valid=false 并给出 error
Message parse(const QByteArray &frame);

// 序列化并追加 '\n' 分隔符
QByteArray pack(const QJsonObject &obj);

// ---- 柜机端上行报文 ----
QByteArray buildRegister(const QString &deviceId, const QString &model,
                         const QString &location, int doorCount, qint64 seq);
QByteArray buildHeartbeat(const QString &deviceId, qint64 seq, int uptimeSec);
QByteArray buildStatusReport(const QString &deviceId, const QJsonArray &doors, qint64 seq);
QByteArray buildDoorEvent(const QString &deviceId, int doorNo, const QString &state,
                          qint64 seq, const QString &reason = QString());
QByteArray buildCmdAck(const QString &deviceId, qint64 seq, qint64 cmdSeq,
                       const QString &command, int doorNo,
                       const QString &result, const QString &code,
                       const QString &message = QString());

// ---- 主机端下行报文 ----
QByteArray buildOpenDoor(const QString &deviceId, qint64 seq, int doorNo,
                         const QString &parcelCode, int timeoutMs = 5000);
QByteArray buildSyncStatus(const QString &deviceId, qint64 seq);

// ---- 展示辅助 ----
QString doorStateText(const QString &state);
QString eventLevel(const QString &eventType);   // info / warning / critical
QString currentTimestampString();

} // namespace proto

Q_DECLARE_METATYPE(proto::Message)

#endif // PROTOCOL_H
