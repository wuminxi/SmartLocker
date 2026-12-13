#include "database.h"

#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>
#include <QDebug>

namespace {
constexpr char kConnection[] = "smartlocker_main";
const char *kDateTimeFmt = "yyyy-MM-dd HH:mm:ss";
}

Database::Database()
    : m_connectionName(QString::fromLatin1(kConnection))
{
}

Database::~Database()
{
    close();
}

bool Database::open(const QString &filePath, QString *error)
{
    const QFileInfo info(filePath);
    if (!info.absoluteDir().exists()) {
        QDir().mkpath(info.absolutePath());
    }

    m_filePath = info.absoluteFilePath();

    QSqlDatabase db = QSqlDatabase::contains(m_connectionName)
                          ? QSqlDatabase::database(m_connectionName, false)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_filePath);

    if (!db.open()) {
        if (error)
            *error = db.lastError().text();
        return false;
    }

    m_open = true;
    initSchema();
    return true;
}

void Database::close()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen())
                db.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_open = false;
}

bool Database::exec(const QString &sql, QString *error) const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(sql)) {
        if (error)
            *error = q.lastError().text();
        qWarning() << "SQL 执行失败:" << sql << q.lastError().text();
        return false;
    }
    return true;
}

void Database::initSchema()
{
    exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS devices("
        "  device_id TEXT PRIMARY KEY,"
        "  model TEXT, location TEXT, door_count INTEGER DEFAULT 0,"
        "  online INTEGER DEFAULT 0, last_seen TEXT, created_at TEXT)"));

    exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS doors("
        "  device_id TEXT NOT NULL, door_no INTEGER NOT NULL,"
        "  state TEXT DEFAULT 'idle', parcel_code TEXT, note TEXT, updated_at TEXT,"
        "  PRIMARY KEY(device_id, door_no))"));

    exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS events("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, ts TEXT, device_id TEXT, door_no INTEGER,"
        "  type TEXT, level TEXT, message TEXT, acked INTEGER DEFAULT 0)"));

    exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS commands("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, ts TEXT, device_id TEXT, door_no INTEGER,"
        "  command TEXT, seq INTEGER, status TEXT, retries INTEGER DEFAULT 0, finished_at TEXT)"));

    exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS comm_logs("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, ts TEXT, direction TEXT, device_id TEXT,"
        "  msg_type TEXT, raw TEXT, ok INTEGER)"));

    exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_events_ts ON events(ts)"));
    exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_logs_ts ON comm_logs(ts)"));
    exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_doors_code ON doors(parcel_code)"));
}

// ---------------- 设备 ----------------

QVector<DeviceRecord> Database::loadDevices() const
{
    QVector<DeviceRecord> list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral(
            "SELECT d.device_id, d.model, d.location, d.door_count, d.online, d.last_seen,"
            " (SELECT COUNT(*) FROM events e WHERE e.device_id = d.device_id"
            "   AND e.type = 'door_opened' AND date(e.ts) = date('now','localtime'))"
            " FROM devices d ORDER BY d.device_id"))) {
        qWarning() << "loadDevices 失败:" << q.lastError().text();
        return list;
    }
    while (q.next()) {
        DeviceRecord r;
        r.deviceId = q.value(0).toString();
        r.model = q.value(1).toString();
        r.location = q.value(2).toString();
        r.doorCount = q.value(3).toInt();
        r.online = q.value(4).toInt() != 0;
        r.lastSeen = q.value(5).toString();
        r.openedToday = q.value(6).toInt();
        list.append(r);
    }
    return list;
}

bool Database::upsertDevice(const DeviceRecord &rec)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO devices(device_id, model, location, door_count, online, last_seen, created_at)"
        " VALUES(:id, :model, :loc, :cnt, :online, :seen, :created)"
        " ON CONFLICT(device_id) DO UPDATE SET"
        "   model=excluded.model, location=excluded.location,"
        "   door_count=excluded.door_count, online=excluded.online,"
        "   last_seen=excluded.last_seen"));
    q.bindValue(QStringLiteral(":id"), rec.deviceId);
    q.bindValue(QStringLiteral(":model"), rec.model);
    q.bindValue(QStringLiteral(":loc"), rec.location);
    q.bindValue(QStringLiteral(":cnt"), rec.doorCount);
    q.bindValue(QStringLiteral(":online"), rec.online ? 1 : 0);
    q.bindValue(QStringLiteral(":seen"), rec.lastSeen);
    q.bindValue(QStringLiteral(":created"), proto::currentTimestampString());
    if (!q.exec()) {
        qWarning() << "upsertDevice 失败:" << q.lastError().text();
        return false;
    }
    return true;
}

bool Database::setDeviceOnline(const QString &deviceId, bool online, const QString &ts)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("UPDATE devices SET online=:online, last_seen=:seen WHERE device_id=:id"));
    q.bindValue(QStringLiteral(":online"), online ? 1 : 0);
    q.bindValue(QStringLiteral(":seen"), ts);
    q.bindValue(QStringLiteral(":id"), deviceId);
    return q.exec();
}

bool Database::updateDeviceLastSeen(const QString &deviceId, const QString &ts)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("UPDATE devices SET last_seen=:seen, online=1 WHERE device_id=:id"));
    q.bindValue(QStringLiteral(":seen"), ts);
    q.bindValue(QStringLiteral(":id"), deviceId);
    return q.exec();
}

// ---------------- 格口 ----------------

QVector<DoorRecord> Database::loadDoors(const QString &deviceId) const
{
    QVector<DoorRecord> list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT device_id, door_no, state, parcel_code, note, updated_at"
        " FROM doors WHERE device_id=:id ORDER BY door_no"));
    q.bindValue(QStringLiteral(":id"), deviceId);
    if (!q.exec()) {
        qWarning() << "loadDoors 失败:" << q.lastError().text();
        return list;
    }
    while (q.next()) {
        DoorRecord r;
        r.deviceId = q.value(0).toString();
        r.doorNo = q.value(1).toInt();
        r.state = q.value(2).toString();
        r.parcelCode = q.value(3).toString();
        r.note = q.value(4).toString();
        r.updatedAt = q.value(5).toString();
        list.append(r);
    }
    return list;
}

bool Database::ensureDoors(const QString &deviceId, int doorCount)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO doors(device_id, door_no, state, updated_at)"
        " VALUES(:id, :no, 'idle', :ts)"));
    const QString ts = proto::currentTimestampString();
    for (int i = 1; i <= doorCount; ++i) {
        q.bindValue(QStringLiteral(":id"), deviceId);
        q.bindValue(QStringLiteral(":no"), i);
        q.bindValue(QStringLiteral(":ts"), ts);
        if (!q.exec())
            return false;
    }
    return true;
}

bool Database::saveDoor(const DoorRecord &rec)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO doors(device_id, door_no, state, parcel_code, note, updated_at)"
        " VALUES(:id, :no, :state, :code, :note, :ts)"
        " ON CONFLICT(device_id, door_no) DO UPDATE SET"
        "   state=excluded.state, parcel_code=excluded.parcel_code,"
        "   note=excluded.note, updated_at=excluded.updated_at"));
    q.bindValue(QStringLiteral(":id"), rec.deviceId);
    q.bindValue(QStringLiteral(":no"), rec.doorNo);
    q.bindValue(QStringLiteral(":state"), rec.state);
    q.bindValue(QStringLiteral(":code"), rec.parcelCode);
    q.bindValue(QStringLiteral(":note"), rec.note);
    q.bindValue(QStringLiteral(":ts"), rec.updatedAt.isEmpty() ? proto::currentTimestampString()
                                                              : rec.updatedAt);
    if (!q.exec()) {
        qWarning() << "saveDoor 失败:" << q.lastError().text();
        return false;
    }
    return true;
}

bool Database::findDoorByCode(const QString &parcelCode, QString *deviceId, int *doorNo) const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT device_id, door_no FROM doors"
        " WHERE parcel_code=:code AND state='occupied' LIMIT 1"));
    q.bindValue(QStringLiteral(":code"), parcelCode);
    if (!q.exec() || !q.next())
        return false;
    if (deviceId)
        *deviceId = q.value(0).toString();
    if (doorNo)
        *doorNo = q.value(1).toInt();
    return true;
}

bool Database::isCodeTaken(const QString &parcelCode) const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM doors WHERE parcel_code=:code"));
    q.bindValue(QStringLiteral(":code"), parcelCode);
    if (!q.exec() || !q.next())
        return false;
    return q.value(0).toInt() > 0;
}

QVector<StatusCount> Database::doorStateCounts() const
{
    QVector<StatusCount> list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral("SELECT state, COUNT(*) FROM doors GROUP BY state"))) {
        return list;
    }
    while (q.next()) {
        StatusCount s;
        s.state = q.value(0).toString();
        s.count = q.value(1).toInt();
        list.append(s);
    }
    return list;
}

int Database::totalDoors() const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM doors")) || !q.next())
        return 0;
    return q.value(0).toInt();
}

int Database::occupiedDoors() const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM doors WHERE state='occupied'")) || !q.next())
        return 0;
    return q.value(0).toInt();
}

// ---------------- 事件 ----------------

qint64 Database::addEvent(EventRecord &rec)
{
    if (rec.ts.isEmpty())
        rec.ts = proto::currentTimestampString();
    if (rec.level.isEmpty())
        rec.level = proto::eventLevel(rec.type);

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO events(ts, device_id, door_no, type, level, message, acked)"
        " VALUES(:ts, :dev, :door, :type, :level, :msg, :acked)"));
    q.bindValue(QStringLiteral(":ts"), rec.ts);
    q.bindValue(QStringLiteral(":dev"), rec.deviceId);
    q.bindValue(QStringLiteral(":door"), rec.doorNo);
    q.bindValue(QStringLiteral(":type"), rec.type);
    q.bindValue(QStringLiteral(":level"), rec.level);
    q.bindValue(QStringLiteral(":msg"), rec.message);
    q.bindValue(QStringLiteral(":acked"), rec.acked ? 1 : 0);
    if (!q.exec()) {
        qWarning() << "addEvent 失败:" << q.lastError().text();
        return -1;
    }
    rec.id = q.lastInsertId().toLongLong();
    return rec.id;
}

QVector<EventRecord> Database::loadEvents(int limit, const QString &typeFilter,
                                         const QString &deviceFilter) const
{
    QVector<EventRecord> list;
    QString sql = QStringLiteral(
        "SELECT id, ts, device_id, door_no, type, level, message, acked FROM events WHERE 1=1");
    if (!typeFilter.isEmpty() && typeFilter != QStringLiteral("all"))
        sql += QStringLiteral(" AND level=:level");
    if (!deviceFilter.isEmpty() && deviceFilter != QStringLiteral("all"))
        sql += QStringLiteral(" AND device_id=:dev");
    sql += QStringLiteral(" ORDER BY id DESC LIMIT :lim");

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(sql);
    if (!typeFilter.isEmpty() && typeFilter != QStringLiteral("all"))
        q.bindValue(QStringLiteral(":level"), typeFilter);
    if (!deviceFilter.isEmpty() && deviceFilter != QStringLiteral("all"))
        q.bindValue(QStringLiteral(":dev"), deviceFilter);
    q.bindValue(QStringLiteral(":lim"), limit);
    if (!q.exec()) {
        qWarning() << "loadEvents 失败:" << q.lastError().text();
        return list;
    }
    while (q.next()) {
        EventRecord r;
        r.id = q.value(0).toLongLong();
        r.ts = q.value(1).toString();
        r.deviceId = q.value(2).toString();
        r.doorNo = q.value(3).toInt();
        r.type = q.value(4).toString();
        r.level = q.value(5).toString();
        r.message = q.value(6).toString();
        r.acked = q.value(7).toInt() != 0;
        list.append(r);
    }
    return list;
}

int Database::unackedEventCount() const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral(
            "SELECT COUNT(*) FROM events WHERE acked=0 AND level IN ('warning','critical')"))
        || !q.next()) {
        return 0;
    }
    return q.value(0).toInt();
}

bool Database::ackEvent(qint64 id)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("UPDATE events SET acked=1 WHERE id=:id"));
    q.bindValue(QStringLiteral(":id"), id);
    return q.exec();
}

// ---------------- 命令 ----------------

qint64 Database::addCommand(CommandRecord &rec)
{
    if (rec.ts.isEmpty())
        rec.ts = proto::currentTimestampString();
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO commands(ts, device_id, door_no, command, seq, status, retries, finished_at)"
        " VALUES(:ts, :dev, :door, :cmd, :seq, :status, :retries, NULL)"));
    q.bindValue(QStringLiteral(":ts"), rec.ts);
    q.bindValue(QStringLiteral(":dev"), rec.deviceId);
    q.bindValue(QStringLiteral(":door"), rec.doorNo);
    q.bindValue(QStringLiteral(":cmd"), rec.command);
    q.bindValue(QStringLiteral(":seq"), static_cast<qlonglong>(rec.seq));
    q.bindValue(QStringLiteral(":status"), rec.status);
    q.bindValue(QStringLiteral(":retries"), rec.retries);
    if (!q.exec()) {
        qWarning() << "addCommand 失败:" << q.lastError().text();
        return -1;
    }
    rec.id = q.lastInsertId().toLongLong();
    return rec.id;
}

bool Database::updateCommand(qint64 id, const QString &status, int retries, const QString &finishedAt)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "UPDATE commands SET status=:status, retries=:retries, finished_at=:fin WHERE id=:id"));
    q.bindValue(QStringLiteral(":status"), status);
    q.bindValue(QStringLiteral(":retries"), retries);
    q.bindValue(QStringLiteral(":fin"), finishedAt);
    q.bindValue(QStringLiteral(":id"), id);
    return q.exec();
}

QVector<CommandRecord> Database::recentCommands(int limit) const
{
    QVector<CommandRecord> list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT id, ts, device_id, door_no, command, seq, status, retries, finished_at"
        " FROM commands ORDER BY id DESC LIMIT :lim"));
    q.bindValue(QStringLiteral(":lim"), limit);
    if (!q.exec())
        return list;
    while (q.next()) {
        CommandRecord r;
        r.id = q.value(0).toLongLong();
        r.ts = q.value(1).toString();
        r.deviceId = q.value(2).toString();
        r.doorNo = q.value(3).toInt();
        r.command = q.value(4).toString();
        r.seq = q.value(5).toLongLong();
        r.status = q.value(6).toString();
        r.retries = q.value(7).toInt();
        r.finishedAt = q.value(8).toString();
        list.append(r);
    }
    return list;
}

// ---------------- 通信日志 ----------------

qint64 Database::addLog(const QString &direction, const QString &deviceId, const QString &msgType,
                        const QByteArray &raw, bool ok)
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO comm_logs(ts, direction, device_id, msg_type, raw, ok)"
        " VALUES(:ts, :dir, :dev, :type, :raw, :ok)"));
    q.bindValue(QStringLiteral(":ts"), proto::currentTimestampString());
    q.bindValue(QStringLiteral(":dir"), direction);
    q.bindValue(QStringLiteral(":dev"), deviceId);
    q.bindValue(QStringLiteral(":type"), msgType);
    q.bindValue(QStringLiteral(":raw"), QString::fromUtf8(raw));
    q.bindValue(QStringLiteral(":ok"), ok ? 1 : 0);
    if (!q.exec())
        return -1;
    return q.lastInsertId().toLongLong();
}

QVector<QStringList> Database::loadLogs(int limit, const QString &directionFilter) const
{
    QVector<QStringList> list;
    QString sql = QStringLiteral(
        "SELECT ts, direction, device_id, msg_type, raw, ok FROM comm_logs");
    if (!directionFilter.isEmpty() && directionFilter != QStringLiteral("all"))
        sql += QStringLiteral(" WHERE direction=:dir");
    sql += QStringLiteral(" ORDER BY id DESC LIMIT :lim");

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(sql);
    if (!directionFilter.isEmpty() && directionFilter != QStringLiteral("all"))
        q.bindValue(QStringLiteral(":dir"), directionFilter);
    q.bindValue(QStringLiteral(":lim"), limit);
    if (!q.exec())
        return list;
    while (q.next()) {
        QStringList row;
        row << q.value(0).toString() << q.value(1).toString() << q.value(2).toString()
            << q.value(3).toString() << q.value(4).toString()
            << (q.value(5).toInt() ? QStringLiteral("正常") : QStringLiteral("异常"));
        list.append(row);
    }
    return list;
}

int Database::logCount() const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM comm_logs")) || !q.next())
        return 0;
    return q.value(0).toInt();
}

// ---------------- 统计 ----------------

QVector<HourCount> Database::openCountByHour(int hours) const
{
    QVector<HourCount> list;
    const QDateTime now = QDateTime::currentDateTime();
    QHash<QString, int> buckets;
    for (int i = hours - 1; i >= 0; --i) {
        buckets.insert(now.addSecs(-3600 * i).toString(QStringLiteral("HH:00")), 0);
    }

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT strftime('%H:00', ts), COUNT(*) FROM events"
        " WHERE type='door_opened' AND ts >= :from GROUP BY 1"));
    q.bindValue(QStringLiteral(":from"),
                now.addSecs(-3600 * (hours - 1)).toString(QStringLiteral("yyyy-MM-dd HH:00:00")));
    if (q.exec()) {
        while (q.next()) {
            const QString hour = q.value(0).toString();
            if (buckets.contains(hour))
                buckets[hour] = q.value(1).toInt();
        }
    }

    for (int i = hours - 1; i >= 0; --i) {
        const QString key = now.addSecs(-3600 * i).toString(QStringLiteral("HH:00"));
        HourCount h;
        h.hour = key;
        h.count = buckets.value(key, 0);
        list.append(h);
    }
    return list;
}

int Database::openCountToday() const
{
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM events WHERE type='door_opened' AND date(ts)=date('now','localtime')"));
    if (!q.exec() || !q.next())
        return 0;
    return q.value(0).toInt();
}
