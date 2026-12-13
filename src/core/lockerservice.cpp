#include "lockerservice.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSet>
#include <QDebug>

namespace {
constexpr char kCodeAlphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
constexpr int kMaxRecentKeys = 800;
}

LockerService::LockerService(Database *db, QObject *parent)
    : QObject(parent)
    , m_db(db)
{
    m_heartbeatTimer.setInterval(2000);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &LockerService::checkHeartbeat);
    m_heartbeatTimer.start();

    m_commandTimer.setInterval(500);
    connect(&m_commandTimer, &QTimer::timeout, this, &LockerService::checkCommands);
    m_commandTimer.start();

    m_doorTimer.setInterval(1000);
    connect(&m_doorTimer, &QTimer::timeout, this, &LockerService::checkOpenDoors);
    m_doorTimer.start();

    reloadFromDatabase();
}

void LockerService::reloadFromDatabase()
{
    m_devices = m_db->loadDevices();
    m_doors.clear();
    m_lastSeenMs.clear();
    for (int i = 0; i < m_devices.size(); ++i) {
        const QString id = m_devices.at(i).deviceId;
        m_doors.insert(id, m_db->loadDoors(id));
        // 启动时一律视为离线，等待柜机注册/心跳后再点亮
        m_devices[i].online = false;
        if (!m_devices.at(i).lastSeen.isEmpty()) {
            const QDateTime seen = QDateTime::fromString(m_devices.at(i).lastSeen,
                                                         QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            // 启动时以“很久以前”作为基准，避免刚启动就误判离线/在线
            m_lastSeenMs.insert(id, seen.isValid() ? 0 : 0);
        } else {
            m_lastSeenMs.insert(id, 0);
        }
        m_db->setDeviceOnline(id, false, m_devices.at(i).lastSeen);
    }
    emit devicesChanged();
    emit statsDirty();
}

DeviceRecord LockerService::deviceById(const QString &deviceId) const
{
    for (const DeviceRecord &d : m_devices) {
        if (d.deviceId == deviceId)
            return d;
    }
    return {};
}

int LockerService::deviceIndex(const QString &deviceId) const
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).deviceId == deviceId)
            return i;
    }
    return -1;
}

int LockerService::ensureDevice(const QString &deviceId)
{
    int idx = deviceIndex(deviceId);
    if (idx >= 0)
        return idx;

    DeviceRecord d;
    d.deviceId = deviceId;
    d.model = QStringLiteral("未注册");
    d.location = QStringLiteral("未知位置");
    d.doorCount = 0;
    d.online = false;
    d.lastSeen = proto::currentTimestampString();
    m_devices.append(d);
    m_doors.insert(deviceId, {});
    m_db->upsertDevice(d);
    emit devicesChanged();
    return m_devices.size() - 1;
}

void LockerService::markOnline(const QString &deviceId)
{
    const int idx = ensureDevice(deviceId);
    const bool wasOffline = !m_devices.at(idx).online;
    m_devices[idx].online = true;
    m_devices[idx].lastSeen = proto::currentTimestampString();
    m_lastSeenMs.insert(deviceId, QDateTime::currentMSecsSinceEpoch());
    m_db->updateDeviceLastSeen(deviceId, m_devices.at(idx).lastSeen);

    if (wasOffline) {
        raiseEvent(deviceId, -1, QStringLiteral("device_online"),
                   QStringLiteral("柜机已上线并建立通信链路"));
        emit devicesChanged();
    }
}

void LockerService::onDeviceConnected(const QString &deviceId, const QString &peer)
{
    Q_UNUSED(peer)
    markOnline(deviceId);
    qInfo() << "设备接入:" << deviceId;
}

void LockerService::onDeviceDisconnected(const QString &deviceId)
{
    const int idx = deviceIndex(deviceId);
    if (idx < 0)
        return;
    if (!m_devices.at(idx).online)
        return;
    m_devices[idx].online = false;
    m_db->setDeviceOnline(deviceId, false, proto::currentTimestampString());
    raiseEvent(deviceId, -1, QStringLiteral("device_offline"),
               QStringLiteral("柜机连接断开，已判定为离线"));
    // 该设备未完成的命令全部判超时
    const auto keys = m_pending.keys();
    for (qint64 seq : keys) {
        if (m_pending.value(seq).deviceId != deviceId)
            continue;
        const int doorNo = m_pending.value(seq).doorNo;
        finishCommand(seq, QStringLiteral("timeout"));
        raiseEvent(deviceId, doorNo, QStringLiteral("cmd_timeout"),
                   QStringLiteral("柜机离线，命令 #%1 未能完成").arg(seq));
    }
    emit devicesChanged();
}

void LockerService::onMessageRejected(const QString &peer, const QByteArray &raw, const QString &reason)
{
    Q_UNUSED(raw)
    raiseEvent(QStringLiteral("-"), -1, QStringLiteral("invalid_message"),
               QStringLiteral("来自 %1 的报文被拒绝：%2").arg(peer, reason));
}

void LockerService::onMessageReceived(const proto::Message &msg)
{
    markOnline(msg.deviceId);

    // 重复消息判定：同一设备相同 (seq,type) 在近期内重复出现则忽略并记录
    const QString key = QStringLiteral("%1#%2#%3").arg(msg.deviceId).arg(msg.seq).arg(msg.msgType);
    if (m_recentKeys.contains(key)) {
        raiseEvent(msg.deviceId, -1, QStringLiteral("invalid_message"),
                   QStringLiteral("检测到重复消息 seq=%1 type=%2，已忽略").arg(msg.seq).arg(msg.msgType));
        return;
    }
    m_recentKeys.insert(key);
    m_recentOrder.enqueue(key);
    while (m_recentOrder.size() > kMaxRecentKeys)
        m_recentKeys.remove(m_recentOrder.dequeue());

    const QString type = msg.msgType;

    if (type == QLatin1String(proto::type::Register)) {
        const QJsonObject p = msg.payload;
        const int idx = ensureDevice(msg.deviceId);
        m_devices[idx].model = p.value(QStringLiteral("model")).toString(QStringLiteral("未知型号"));
        m_devices[idx].location = p.value(QStringLiteral("location")).toString(QStringLiteral("未知位置"));
        const int doorCount = p.value(QStringLiteral("door_count")).toInt(0);
        if (doorCount > 0) {
            m_devices[idx].doorCount = doorCount;
            m_db->ensureDoors(msg.deviceId, doorCount);
            m_doors.insert(msg.deviceId, m_db->loadDoors(msg.deviceId));
        }
        DeviceRecord rec = m_devices.at(idx);
        rec.online = true;
        rec.lastSeen = proto::currentTimestampString();
        m_devices[idx] = rec;
        m_db->upsertDevice(rec);
        raiseEvent(msg.deviceId, -1, QStringLiteral("device_online"),
                   QStringLiteral("柜机注册成功：%1，共 %2 个格口")
                       .arg(rec.model).arg(doorCount));
        emit devicesChanged();
        emit doorsChanged(msg.deviceId);
        emit statsDirty();
        return;
    }

    if (type == QLatin1String(proto::type::Heartbeat)) {
        emit devicesChanged();
        return;
    }

    if (type == QLatin1String(proto::type::StatusReport)) {
        const QJsonArray doors = msg.payload.value(QStringLiteral("doors")).toArray();
        QVector<DoorRecord> &list = m_doors[msg.deviceId];
        for (const QJsonValue &v : doors) {
            const QJsonObject o = v.toObject();
            const int no = o.value(QStringLiteral("no")).toInt();
            const QString state = o.value(QStringLiteral("state")).toString();
            if (no <= 0 || state.isEmpty())
                continue;
            for (DoorRecord &d : list) {
                if (d.doorNo != no)
                    continue;
                if (d.state == QLatin1String(proto::door::Occupied)
                    && state == QLatin1String(proto::door::Idle) && !d.parcelCode.isEmpty()) {
                    raiseEvent(msg.deviceId, no, QStringLiteral("parcel_out"),
                               QStringLiteral("%1 号格口包裹已取走（%2）").arg(no).arg(d.parcelCode));
                    d.parcelCode.clear();
                    d.note.clear();
                }
                d.state = state;
                d.updatedAt = proto::currentTimestampString();
                m_db->saveDoor(d);
                break;
            }
        }
        emit doorsChanged(msg.deviceId);
        emit statsDirty();
        return;
    }

    if (type == QLatin1String(proto::type::DoorEvent)) {
        const int no = msg.payload.value(QStringLiteral("door")).toInt();
        const QString state = msg.payload.value(QStringLiteral("state")).toString();
        const QString reason = msg.payload.value(QStringLiteral("reason")).toString();
        const QString openKey = QStringLiteral("%1#%2").arg(msg.deviceId).arg(no);

        if (state == QLatin1String("open") || state == QLatin1String(proto::door::Open)) {
            setDoorState(msg.deviceId, no, proto::door::Open);
            m_openSinceMs.insert(openKey, QDateTime::currentMSecsSinceEpoch());
            raiseEvent(msg.deviceId, no, QStringLiteral("door_opened"),
                       QStringLiteral("%1 号格口柜门已开启").arg(no));
        } else if (state == QLatin1String("closed")) {
            m_openSinceMs.remove(openKey);
            QString code;
            for (const DoorRecord &d : m_doors.value(msg.deviceId)) {
                if (d.doorNo == no) {
                    code = d.parcelCode;
                    break;
                }
            }
            if (!code.isEmpty()) {
                raiseEvent(msg.deviceId, no, QStringLiteral("parcel_out"),
                           QStringLiteral("%1 号格口包裹已取走（%2）").arg(no).arg(code));
                setDoorState(msg.deviceId, no, proto::door::Idle);
                QVector<DoorRecord> &list = m_doors[msg.deviceId];
                for (DoorRecord &d : list) {
                    if (d.doorNo == no) {
                        d.state = QString::fromLatin1(proto::door::Idle);
                        d.parcelCode.clear();
                        d.note.clear();
                        d.updatedAt = proto::currentTimestampString();
                        m_db->saveDoor(d);
                        break;
                    }
                }
            } else {
                setDoorState(msg.deviceId, no, proto::door::Idle);
            }
            raiseEvent(msg.deviceId, no, QStringLiteral("door_closed"),
                       QStringLiteral("%1 号格口柜门已关闭").arg(no));
        } else if (state == QLatin1String("jammed") || state == QLatin1String(proto::door::Fault)) {
            setDoorState(msg.deviceId, no, proto::door::Fault);
            raiseEvent(msg.deviceId, no, QStringLiteral("door_jammed"),
                       QStringLiteral("%1 号格口柜门卡阻%2")
                           .arg(no)
                           .arg(reason.isEmpty() ? QString()
                                                 : QStringLiteral("：") + reason));
        }
        emit doorsChanged(msg.deviceId);
        emit statsDirty();
        return;
    }

    if (type == QLatin1String(proto::type::CmdAck)) {
        const qint64 cmdSeq = static_cast<qint64>(
            msg.payload.value(QStringLiteral("cmd_seq")).toDouble());
        const QString result = msg.payload.value(QStringLiteral("result")).toString();
        const QString code = msg.payload.value(QStringLiteral("code")).toString();
        const QString detail = msg.payload.value(QStringLiteral("message")).toString();
        const int doorNo = msg.payload.value(QStringLiteral("door")).toInt();

        if (!m_pending.contains(cmdSeq)) {
            raiseEvent(msg.deviceId, doorNo, QStringLiteral("invalid_message"),
                       QStringLiteral("收到未匹配的命令应答 cmd_seq=%1（可能为重复应答）").arg(cmdSeq));
            return;
        }

        if (result == QLatin1String("ok")) {
            finishCommand(cmdSeq, QStringLiteral("ok"));
            if (doorNo > 0) {
                const QString before = [&] {
                    for (const DoorRecord &d : m_doors.value(msg.deviceId)) {
                        if (d.doorNo == doorNo)
                            return d.state;
                    }
                    return QString();
                }();
                setDoorState(msg.deviceId, doorNo, proto::door::Open);
                if (before != QLatin1String(proto::door::Open))
                    raiseEvent(msg.deviceId, doorNo, QStringLiteral("door_opened"),
                               QStringLiteral("%1 号格口开柜成功，等待包裹取出").arg(doorNo));
                m_openSinceMs.insert(QStringLiteral("%1#%2").arg(msg.deviceId).arg(doorNo),
                                     QDateTime::currentMSecsSinceEpoch());
                emit doorsChanged(msg.deviceId);
            }
        } else {
            finishCommand(cmdSeq, QStringLiteral("failed"));
            raiseEvent(msg.deviceId, doorNo, QStringLiteral("cmd_failed"),
                       QStringLiteral("命令 #%1 执行失败：%2 %3")
                           .arg(cmdSeq).arg(code, detail));
            if (doorNo > 0) {
                setDoorState(msg.deviceId, doorNo, proto::door::Fault);
                emit doorsChanged(msg.deviceId);
            }
        }
        return;
    }
}

void LockerService::setDoorState(const QString &deviceId, int doorNo, const QString &state,
                                 const QString &note)
{
    QVector<DoorRecord> &list = m_doors[deviceId];
    for (DoorRecord &d : list) {
        if (d.doorNo == doorNo) {
            d.state = state;
            d.updatedAt = proto::currentTimestampString();
            if (!note.isNull())
                d.note = note;
            m_db->saveDoor(d);
            return;
        }
    }
}

void LockerService::raiseEvent(const QString &deviceId, int doorNo, const QString &type,
                               const QString &message)
{
    EventRecord e;
    e.deviceId = deviceId;
    e.doorNo = doorNo;
    e.type = type;
    e.level = proto::eventLevel(type);
    e.message = message;
    e.ts = proto::currentTimestampString();
    m_db->addEvent(e);
    emit eventRaised(e);
}

QString LockerService::generatePickupCode() const
{
    const int len = static_cast<int>(sizeof(kCodeAlphabet)) - 1;
    for (int attempt = 0; attempt < 50; ++attempt) {
        QString code;
        for (int i = 0; i < 6; ++i) {
            code.append(QLatin1Char(kCodeAlphabet[QRandomGenerator::global()->bounded(len)]));
        }
        if (!m_db->isCodeTaken(code))
            return code;
    }
    return QString();
}

bool LockerService::storeParcel(const QString &deviceId, int doorNo, const QString &note,
                                QString *pickupCode, QString *error)
{
    const int idx = deviceIndex(deviceId);
    if (idx < 0) {
        if (error)
            *error = QStringLiteral("柜机不存在");
        return false;
    }

    QVector<DoorRecord> &list = m_doors[deviceId];
    DoorRecord *target = nullptr;
    for (DoorRecord &d : list) {
        if (d.doorNo == doorNo) {
            target = &d;
            break;
        }
    }
    if (!target) {
        if (error)
            *error = QStringLiteral("格口编号超出范围");
        return false;
    }
    if (target->state != QLatin1String(proto::door::Idle)) {
        if (error)
            *error = QStringLiteral("该格口当前状态为「%1」，不可存件")
                         .arg(proto::doorStateText(target->state));
        return false;
    }

    const QString code = generatePickupCode();
    if (code.isEmpty()) {
        if (error)
            *error = QStringLiteral("取件码生成失败，请重试");
        return false;
    }

    target->state = QString::fromLatin1(proto::door::Occupied);
    target->parcelCode = code;
    target->note = note;
    target->updatedAt = proto::currentTimestampString();
    m_db->saveDoor(*target);

    raiseEvent(deviceId, doorNo, QStringLiteral("parcel_in"),
               QStringLiteral("%1 号格口存入包裹，取件码 %2").arg(doorNo).arg(code));

    if (pickupCode)
        *pickupCode = code;
    emit doorsChanged(deviceId);
    emit statsDirty();
    return true;
}

bool LockerService::verifyPickupCode(const QString &code, QString *deviceId, int *doorNo,
                                     QString *error) const
{
    const QString trimmed = code.trimmed().toUpper();
    if (trimmed.isEmpty()) {
        if (error)
            *error = QStringLiteral("请输入取件码");
        return false;
    }
    if (!m_db->findDoorByCode(trimmed, deviceId, doorNo)) {
        if (error)
            *error = QStringLiteral("取件码不存在或包裹已被取走");
        return false;
    }

    for (const DoorRecord &d : m_doors.value(*deviceId)) {
        if (d.doorNo != *doorNo)
            continue;
        if (d.state == QLatin1String(proto::door::Fault)) {
            if (error)
                *error = QStringLiteral("该格口处于故障状态，请联系管理员");
            return false;
        }
        const DeviceRecord dev = deviceById(*deviceId);
        if (!dev.online) {
            if (error)
                *error = QStringLiteral("柜机 %1 当前离线，无法开柜").arg(*deviceId);
            return false;
        }
        return true;
    }

    if (error)
        *error = QStringLiteral("格口状态异常");
    return false;
}

bool LockerService::openDoorByCode(const QString &code, QString *error)
{
    QString deviceId;
    int doorNo = 0;
    if (!verifyPickupCode(code, &deviceId, &doorNo, error))
        return false;
    return sendCommand(deviceId, doorNo, QString::fromLatin1(proto::cmd::OpenDoor),
                       code.trimmed().toUpper(), error);
}

bool LockerService::openDoorDirect(const QString &deviceId, int doorNo, QString *error)
{
    const DeviceRecord dev = deviceById(deviceId);
    if (dev.deviceId.isEmpty()) {
        if (error)
            *error = QStringLiteral("柜机不存在");
        return false;
    }
    if (!dev.online) {
        if (error)
            *error = QStringLiteral("柜机离线，无法下发开柜命令");
        return false;
    }
    QString code;
    for (const DoorRecord &d : m_doors.value(deviceId)) {
        if (d.doorNo == doorNo)
            code = d.parcelCode;
    }
    return sendCommand(deviceId, doorNo, QString::fromLatin1(proto::cmd::OpenDoor), code, error);
}

bool LockerService::releaseDoor(const QString &deviceId, int doorNo, QString *error)
{
    QVector<DoorRecord> &list = m_doors[deviceId];
    for (DoorRecord &d : list) {
        if (d.doorNo != doorNo)
            continue;
        d.state = QString::fromLatin1(proto::door::Idle);
        d.parcelCode.clear();
        d.note.clear();
        d.updatedAt = proto::currentTimestampString();
        m_db->saveDoor(d);
        emit doorsChanged(deviceId);
        emit statsDirty();
        return true;
    }
    if (error)
        *error = QStringLiteral("格口不存在");
    return false;
}

void LockerService::requestSync(const QString &deviceId)
{
    const qint64 seq = ++m_cmdSeq;
    emit sendFrameRequested(deviceId, proto::buildSyncStatus(deviceId, seq));
}

bool LockerService::sendCommand(const QString &deviceId, int doorNo, const QString &command,
                                const QString &parcelCode, QString *error)
{
    // 同一格口已有未完成命令时拒绝重复下发
    for (const PendingCommand &p : m_pending) {
        if (p.deviceId == deviceId && p.doorNo == doorNo) {
            if (error)
                *error = QStringLiteral("该格口已有命令正在执行，请稍候");
            return false;
        }
    }

    const qint64 seq = ++m_cmdSeq;
    PendingCommand p;
    p.id = 0;
    p.deviceId = deviceId;
    p.doorNo = doorNo;
    p.command = command;
    p.seq = seq;
    p.sentAtMs = QDateTime::currentMSecsSinceEpoch();
    p.retries = 0;
    p.parcelCode = parcelCode;

    CommandRecord rec;
    rec.deviceId = deviceId;
    rec.doorNo = doorNo;
    rec.command = command;
    rec.seq = seq;
    rec.status = QStringLiteral("pending");
    rec.ts = proto::currentTimestampString();
    p.id = m_db->addCommand(rec);
    m_pending.insert(seq, p);

    emit sendFrameRequested(deviceId, proto::buildOpenDoor(deviceId, seq, doorNo, parcelCode));
    emit commandUpdated(p.id, QStringLiteral("pending"));
    if (qEnvironmentVariableIsSet("SMARTLOCKER_DEBUG"))
        qInfo() << "下发开柜命令" << deviceId << doorNo << seq;
    return true;
}

void LockerService::finishCommand(qint64 seq, const QString &status)
{
    if (!m_pending.contains(seq))
        return;
    const PendingCommand p = m_pending.take(seq);
    m_db->updateCommand(p.id, status, p.retries, proto::currentTimestampString());
    emit commandUpdated(p.id, status);
}

void LockerService::checkCommands()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto seqs = m_pending.keys();
    for (qint64 seq : seqs) {
        PendingCommand p = m_pending.value(seq);
        if (now - p.sentAtMs < m_commandTimeoutMs)
            continue;

        if (p.retries < m_maxRetries) {
            p.retries += 1;
            p.sentAtMs = now;
            m_pending.insert(seq, p);
            emit sendFrameRequested(p.deviceId,
                                    proto::buildOpenDoor(p.deviceId, p.seq, p.doorNo, p.parcelCode));
            emit commandUpdated(p.id, QStringLiteral("retry"));
            raiseEvent(p.deviceId, p.doorNo, QStringLiteral("cmd_timeout"),
                       QStringLiteral("命令 #%1 在 %2 ms 内无应答，已发起第 %3 次重试")
                           .arg(seq).arg(m_commandTimeoutMs).arg(p.retries));
        } else {
            const int doorNo = p.doorNo;
            const QString deviceId = p.deviceId;
            const qint64 id = p.id;
            m_pending.remove(seq);
            m_db->updateCommand(id, QStringLiteral("timeout"), p.retries,
                                proto::currentTimestampString());
            emit commandUpdated(id, QStringLiteral("timeout"));
            raiseEvent(deviceId, doorNo, QStringLiteral("cmd_timeout"),
                       QStringLiteral("命令 #%1 重试 %2 次后仍无应答，判定超时").arg(seq).arg(p.retries));
            emit toast(QStringLiteral("柜机 %1 命令超时无应答").arg(deviceId),
                       QStringLiteral("critical"));
        }
    }
}

void LockerService::checkHeartbeat()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool changed = false;
    for (int i = 0; i < m_devices.size(); ++i) {
        if (!m_devices.at(i).online)
            continue;
        const qint64 last = m_lastSeenMs.value(m_devices.at(i).deviceId, 0);
        if (now - last > m_heartbeatTimeoutMs) {
            m_devices[i].online = false;
            m_db->setDeviceOnline(m_devices.at(i).deviceId, false, m_devices.at(i).lastSeen);
            raiseEvent(m_devices.at(i).deviceId, -1, QStringLiteral("device_offline"),
                       QStringLiteral("超过 %1 秒未收到心跳，判定离线")
                           .arg(m_heartbeatTimeoutMs / 1000));
            changed = true;
        }
    }
    if (changed) {
        emit devicesChanged();
        emit statsDirty();
    }
}

void LockerService::checkOpenDoors()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto keys = m_openSinceMs.keys();
    for (const QString &key : keys) {
        if (now - m_openSinceMs.value(key) < m_doorOpenTimeoutMs)
            continue;
        m_openSinceMs.remove(key);
        const QStringList parts = key.split(QLatin1Char('#'));
        if (parts.size() != 2)
            continue;
        const QString deviceId = parts.at(0);
        const int doorNo = parts.at(1).toInt();
        setDoorState(deviceId, doorNo, proto::door::Fault);
        raiseEvent(deviceId, doorNo, QStringLiteral("door_timeout"),
                   QStringLiteral("%1 号格口开启超过 %2 秒未关闭，已标记故障")
                       .arg(doorNo).arg(m_doorOpenTimeoutMs / 1000));
        emit doorsChanged(deviceId);
        emit toast(QStringLiteral("格口 %1-%2 柜门未关闭").arg(deviceId).arg(doorNo),
                   QStringLiteral("warning"));
    }
}

int LockerService::onlineDeviceCount() const
{
    int n = 0;
    for (const DeviceRecord &d : m_devices) {
        if (d.online)
            ++n;
    }
    return n;
}

int LockerService::occupiedDoorCount() const
{
    int n = 0;
    for (const QVector<DoorRecord> &list : m_doors) {
        for (const DoorRecord &d : list) {
            if (d.state == QLatin1String(proto::door::Occupied))
                ++n;
        }
    }
    return n;
}

int LockerService::totalDoorCount() const
{
    int n = 0;
    for (const QVector<DoorRecord> &list : m_doors)
        n += list.size();
    return n;
}
