#ifndef LOCKERSERVICE_H
#define LOCKERSERVICE_H

#include <QHash>
#include <QObject>
#include <QQueue>
#include <QSet>
#include <QTimer>
#include <QVector>

#include "database.h"
#include "protocol.h"

// 业务逻辑层：设备接入状态、格口状态机、取件码校验、开柜命令与超时应答、
// 异常事件生成。界面层只调用本类接口，不直接接触通信细节。
class LockerService : public QObject
{
    Q_OBJECT
public:
    explicit LockerService(Database *db, QObject *parent = nullptr);

    // ---- 供界面调用 ----
    QVector<DeviceRecord> devices() const { return m_devices; }
    QVector<DoorRecord> doors(const QString &deviceId) const { return m_doors.value(deviceId); }
    DeviceRecord deviceById(const QString &deviceId) const;
    int deviceIndex(const QString &deviceId) const;

    bool storeParcel(const QString &deviceId, int doorNo, const QString &note,
                     QString *pickupCode, QString *error);
    bool verifyPickupCode(const QString &code, QString *deviceId, int *doorNo, QString *error) const;
    bool openDoorByCode(const QString &code, QString *error);
    bool openDoorDirect(const QString &deviceId, int doorNo, QString *error);
    bool releaseDoor(const QString &deviceId, int doorNo, QString *error);
    void requestSync(const QString &deviceId);

    QString generatePickupCode() const;
    int onlineDeviceCount() const;
    int occupiedDoorCount() const;
    int totalDoorCount() const;
    int pendingCommandCount() const { return m_pending.size(); }

    // 心跳/命令超时参数（可在设置中调整，默认值见 cpp）
    void setHeartbeatTimeoutMs(int ms) { m_heartbeatTimeoutMs = ms; }
    int heartbeatTimeoutMs() const { return m_heartbeatTimeoutMs; }

signals:
    void devicesChanged();
    void doorsChanged(const QString &deviceId);
    void eventRaised(const EventRecord &event);
    void commandUpdated(qint64 commandId, const QString &status);
    void toast(const QString &message, const QString &level);
    void sendFrameRequested(const QString &deviceId, const QByteArray &frame);
    void statsDirty();

public slots:
    void onMessageReceived(const proto::Message &msg);
    void onDeviceConnected(const QString &deviceId, const QString &peer);
    void onDeviceDisconnected(const QString &deviceId);
    void onMessageRejected(const QString &peer, const QByteArray &raw, const QString &reason);
    void reloadFromDatabase();

private slots:
    void checkHeartbeat();
    void checkCommands();
    void checkOpenDoors();

private:
    struct PendingCommand
    {
        qint64 id = 0;
        QString deviceId;
        int doorNo = 0;
        QString command;
        qint64 seq = 0;
        qint64 sentAtMs = 0;
        int retries = 0;
        QString parcelCode;
    };

    int ensureDevice(const QString &deviceId);
    void markOnline(const QString &deviceId);
    void setDoorState(const QString &deviceId, int doorNo, const QString &state,
                      const QString &note = QString());
    void raiseEvent(const QString &deviceId, int doorNo, const QString &type, const QString &message);
    void finishCommand(qint64 seq, const QString &status);
    bool sendCommand(const QString &deviceId, int doorNo, const QString &command,
                     const QString &parcelCode, QString *error);
    QString randomCode(int length) const;

    Database *m_db = nullptr;
    QVector<DeviceRecord> m_devices;
    QHash<QString, QVector<DoorRecord>> m_doors;
    QHash<QString, qint64> m_lastSeenMs;
    QHash<qint64, PendingCommand> m_pending;
    QHash<QString, qint64> m_openSinceMs;   // "deviceId#door" -> 开启时刻
    QSet<QString> m_recentKeys;             // 近期消息指纹，用于重复消息判定
    QQueue<QString> m_recentOrder;

    QTimer m_heartbeatTimer;
    QTimer m_commandTimer;
    QTimer m_doorTimer;

    qint64 m_cmdSeq = 1000;
    int m_heartbeatTimeoutMs = 15000;
    int m_commandTimeoutMs = 3000;
    int m_maxRetries = 1;
    int m_doorOpenTimeoutMs = 60000;
};

#endif // LOCKERSERVICE_H
