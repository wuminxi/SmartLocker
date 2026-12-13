#include "virtualdevice.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QTimer>

VirtualDevice::VirtualDevice(const QString &deviceId, const QString &model, const QString &location,
                             int doorCount, QObject *parent)
    : QObject(parent)
    , m_deviceId(deviceId)
    , m_model(model)
    , m_location(location)
{
    for (int i = 1; i <= doorCount; ++i) {
        Door d;
        d.no = i;
        d.state = QString::fromLatin1(proto::door::Idle);
        m_doors.append(d);
    }

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &VirtualDevice::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &VirtualDevice::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &VirtualDevice::onReadyRead);

    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setInterval(3000);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &VirtualDevice::sendHeartbeat);

    m_reportTimer = new QTimer(this);
    m_reportTimer->setInterval(5000);
    connect(m_reportTimer, &QTimer::timeout, this, &VirtualDevice::sendStatusReport);
}

bool VirtualDevice::isConnected() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}

void VirtualDevice::connectToServer(const QString &host, quint16 port)
{
    if (isConnected())
        return;
    m_buffer.clear();
    emit logMessage(m_deviceId, QStringLiteral("系统"),
                    QStringLiteral("尝试连接 %1:%2").arg(host).arg(port));
    m_socket->connectToHost(host, port);
}

void VirtualDevice::disconnectFromServer()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
}

void VirtualDevice::onConnected()
{
    m_seq = 0;
    m_heartbeatTimer->start();
    m_reportTimer->start();
    emit connectionChanged(m_deviceId, true);
    emit logMessage(m_deviceId, QStringLiteral("发送"), QStringLiteral("TCP 连接建立，发送注册报文"));

    sendJson(proto::buildRegister(m_deviceId, m_model, m_location, m_doors.size(), ++m_seq));
    sendStatusReport();
}

void VirtualDevice::onDisconnected()
{
    m_heartbeatTimer->stop();
    m_reportTimer->stop();
    emit connectionChanged(m_deviceId, false);
    emit logMessage(m_deviceId, QStringLiteral("系统"), QStringLiteral("TCP 连接已断开"));
}

void VirtualDevice::sendJson(const QByteArray &frame)
{
    if (!isConnected()) {
        emit logMessage(m_deviceId, QStringLiteral("错误"), QStringLiteral("未连接，报文丢弃"));
        return;
    }

    // 故障注入：丢包
    if (m_lossPercent > 0 && QRandomGenerator::global()->bounded(100) < m_lossPercent) {
        emit logMessage(m_deviceId, QStringLiteral("丢包"),
                        QStringLiteral("[注入丢包] %1").arg(QString::fromUtf8(frame).trimmed()));
        return;
    }

    const QString text = QString::fromUtf8(frame).trimmed();
    if (m_latencyMs > 0) {
        // 故障注入：网络延迟
        QTimer::singleShot(m_latencyMs, this, [this, frame, text] {
            if (isConnected()) {
                m_socket->write(frame);
                m_socket->flush();
                emit logMessage(m_deviceId, QStringLiteral("发送"),
                                QStringLiteral("[延迟 %1ms] %2").arg(m_latencyMs).arg(text));
            }
        });
        return;
    }

    m_socket->write(frame);
    m_socket->flush();
    emit logMessage(m_deviceId, QStringLiteral("发送"), text);
}

void VirtualDevice::sendHeartbeat()
{
    if (!isConnected() || !m_onlineMode)
        return;
    sendJson(proto::buildHeartbeat(m_deviceId, ++m_seq, 3600));
}

void VirtualDevice::sendStatusReport()
{
    if (!isConnected() || !m_onlineMode)
        return;
    sendJson(proto::buildStatusReport(m_deviceId, doorsToJson(), ++m_seq));
}

QJsonArray VirtualDevice::doorsToJson() const
{
    QJsonArray arr;
    for (const Door &d : m_doors) {
        QJsonObject o;
        o.insert(QStringLiteral("no"), d.no);
        o.insert(QStringLiteral("state"), d.state);
        arr.append(o);
    }
    return arr;
}

void VirtualDevice::onReadyRead()
{
    m_buffer.append(m_socket->readAll());
    while (true) {
        const int idx = m_buffer.indexOf('\n');
        if (idx < 0)
            break;
        QByteArray frame = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);
        if (frame.trimmed().isEmpty())
            continue;
        emit logMessage(m_deviceId, QStringLiteral("接收"), QString::fromUtf8(frame).trimmed());

        const proto::Message msg = proto::parse(frame);
        if (!msg.valid) {
            emit logMessage(m_deviceId, QStringLiteral("错误"),
                            QStringLiteral("报文解析失败：%1").arg(msg.error));
            continue;
        }
        if (msg.msgType == QLatin1String(proto::type::Command))
            handleCommand(msg);
    }
}

void VirtualDevice::handleCommand(const proto::Message &msg)
{
    const QString command = msg.payload.value(QStringLiteral("command")).toString();
    const int doorNo = msg.payload.value(QStringLiteral("door")).toInt();
    const qint64 cmdSeq = msg.seq;

    emit logMessage(m_deviceId, QStringLiteral("命令"),
                    QStringLiteral("收到命令 %1（seq=%2，door=%3）")
                        .arg(command).arg(cmdSeq).arg(doorNo));

    if (command == QLatin1String(proto::cmd::SyncStatus)) {
        sendStatusReport();
        return;
    }

    if (command != QLatin1String(proto::cmd::OpenDoor))
        return;

    // 故障注入：不响应命令（用于测试主机超时重试）
    if (m_ignoreCommands) {
        emit logMessage(m_deviceId, QStringLiteral("故障"),
                        QStringLiteral("[注入] 忽略开柜命令 seq=%1，不返回应答").arg(cmdSeq));
        return;
    }

    Door *door = doorAt(doorNo);
    if (!door) {
        sendAck(cmdSeq, command, doorNo, QStringLiteral("error"), QStringLiteral("DOOR_NOT_FOUND"),
                QStringLiteral("格口不存在"));
        return;
    }
    if (m_jammed.contains(doorNo)) {
        sendAck(cmdSeq, command, doorNo, QStringLiteral("error"), QStringLiteral("DOOR_JAMMED"),
                QStringLiteral("柜门机械卡阻"));
        emit logMessage(m_deviceId, QStringLiteral("故障"),
                        QStringLiteral("[注入] %1 号格口卡阻，返回错误应答").arg(doorNo));
        return;
    }
    if (door->state == QLatin1String(proto::door::Fault)) {
        sendAck(cmdSeq, command, doorNo, QStringLiteral("error"), QStringLiteral("DOOR_FAULT"),
                QStringLiteral("格口处于故障状态"));
        return;
    }

    // 正常开柜：应答 + 门事件 + 2 秒后自动关闭
    sendAck(cmdSeq, command, doorNo, QStringLiteral("ok"), QStringLiteral("0"),
            QStringLiteral("柜门已打开"));
    door->state = QString::fromLatin1(proto::door::Open);
    emit stateChanged(m_deviceId);
    sendJson(proto::buildDoorEvent(m_deviceId, doorNo, QStringLiteral("open"), ++m_seq,
                                   QStringLiteral("open_door")));

    QTimer::singleShot(2000, this, [this, doorNo] {
        Door *d = doorAt(doorNo);
        if (!d)
            return;
        d->state = QString::fromLatin1(proto::door::Idle);
        d->code.clear();
        emit stateChanged(m_deviceId);
        sendJson(proto::buildDoorEvent(m_deviceId, doorNo, QStringLiteral("closed"), ++m_seq));
        sendStatusReport();
    });
}

void VirtualDevice::sendAck(qint64 cmdSeq, const QString &command, int doorNo, const QString &result,
                            const QString &code, const QString &message)
{
    sendJson(proto::buildCmdAck(m_deviceId, ++m_seq, cmdSeq, command, doorNo, result, code, message));
}

VirtualDevice::Door *VirtualDevice::doorAt(int doorNo)
{
    for (Door &d : m_doors) {
        if (d.no == doorNo)
            return &d;
    }
    return nullptr;
}

void VirtualDevice::putParcel(int doorNo)
{
    Door *d = doorAt(doorNo);
    if (!d || d->state != QLatin1String(proto::door::Idle))
        return;
    d->state = QString::fromLatin1(proto::door::Occupied);
    emit stateChanged(m_deviceId);
    emit logMessage(m_deviceId, QStringLiteral("模拟"),
                    QStringLiteral("%1 号格口放入包裹").arg(doorNo));
    sendStatusReport();
}

void VirtualDevice::takeParcel(int doorNo)
{
    Door *d = doorAt(doorNo);
    if (!d || d->state != QLatin1String(proto::door::Occupied))
        return;
    d->state = QString::fromLatin1(proto::door::Idle);
    d->code.clear();
    emit stateChanged(m_deviceId);
    emit logMessage(m_deviceId, QStringLiteral("模拟"),
                    QStringLiteral("%1 号格口取出包裹").arg(doorNo));
    sendStatusReport();
}

void VirtualDevice::toggleDoorState(int doorNo)
{
    Door *d = doorAt(doorNo);
    if (!d)
        return;
    if (d->state == QLatin1String(proto::door::Idle))
        putParcel(doorNo);
    else if (d->state == QLatin1String(proto::door::Occupied))
        takeParcel(doorNo);
}

void VirtualDevice::setDoorJammed(int doorNo, bool jammed)
{
    if (jammed)
        m_jammed.insert(doorNo);
    else
        m_jammed.remove(doorNo);

    Door *d = doorAt(doorNo);
    if (d && jammed) {
        d->state = QString::fromLatin1(proto::door::Fault);
        sendJson(proto::buildDoorEvent(m_deviceId, doorNo, QStringLiteral("jammed"), ++m_seq,
                                       QStringLiteral("机械卡阻")));
        emit stateChanged(m_deviceId);
    }
}
