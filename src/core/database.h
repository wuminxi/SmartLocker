#ifndef DATABASE_H
#define DATABASE_H

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVector>
#include <QtGlobal>

#include "protocol.h"

// ---- 持久化记录 ----
struct DeviceRecord
{
    QString deviceId;
    QString model;
    QString location;
    int doorCount = 0;
    bool online = false;
    QString lastSeen;
    int openedToday = 0;
};

struct DoorRecord
{
    QString deviceId;
    int doorNo = 0;
    QString state = QStringLiteral("idle");
    QString parcelCode;
    QString note;
    QString updatedAt;
};

struct EventRecord
{
    qint64 id = 0;
    QString ts;
    QString deviceId;
    int doorNo = -1;
    QString type;
    QString level;
    QString message;
    bool acked = false;
};

struct CommandRecord
{
    qint64 id = 0;
    QString ts;
    QString deviceId;
    int doorNo = -1;
    QString command;
    qint64 seq = 0;
    QString status;   // pending / ok / failed / timeout
    int retries = 0;
    QString finishedAt;
};

struct StatusCount
{
    QString state;
    int count = 0;
};

struct HourCount
{
    QString hour;   // HH:00
    int count = 0;
};

// SQLite 数据访问层。所有写操作立即落库，界面通过模型读取内存快照。
class Database
{
public:
    Database();
    ~Database();

    bool open(const QString &filePath, QString *error = nullptr);
    void close();
    QString filePath() const { return m_filePath; }

    // 设备
    QVector<DeviceRecord> loadDevices() const;
    bool upsertDevice(const DeviceRecord &rec);
    bool setDeviceOnline(const QString &deviceId, bool online, const QString &ts);
    bool updateDeviceLastSeen(const QString &deviceId, const QString &ts);

    // 格口
    QVector<DoorRecord> loadDoors(const QString &deviceId) const;
    bool ensureDoors(const QString &deviceId, int doorCount);
    bool saveDoor(const DoorRecord &rec);
    bool findDoorByCode(const QString &parcelCode, QString *deviceId, int *doorNo) const;
    bool isCodeTaken(const QString &parcelCode) const;
    QVector<StatusCount> doorStateCounts() const;
    int totalDoors() const;
    int occupiedDoors() const;

    // 事件
    qint64 addEvent(EventRecord &rec);
    QVector<EventRecord> loadEvents(int limit = 300, const QString &typeFilter = QString(),
                                   const QString &deviceFilter = QString()) const;
    int unackedEventCount() const;
    bool ackEvent(qint64 id);

    // 命令
    qint64 addCommand(CommandRecord &rec);
    bool updateCommand(qint64 id, const QString &status, int retries, const QString &finishedAt);
    QVector<CommandRecord> recentCommands(int limit = 50) const;

    // 通信日志
    qint64 addLog(const QString &direction, const QString &deviceId, const QString &msgType,
                  const QByteArray &raw, bool ok);
    QVector<QStringList> loadLogs(int limit = 400, const QString &directionFilter = QString()) const;
    int logCount() const;

    // 统计
    QVector<HourCount> openCountByHour(int hours = 12) const;
    int openCountToday() const;

private:
    bool exec(const QString &sql, QString *error = nullptr) const;
    void initSchema();

    QString m_filePath;
    QString m_connectionName;
    bool m_open = false;
};

#endif // DATABASE_H
