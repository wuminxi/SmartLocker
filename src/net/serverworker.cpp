#include "serverworker.h"

#include "clientsession.h"

#include <QDebug>
#include <QTcpServer>
#include <QTcpSocket>

ServerWorker::ServerWorker(QObject *parent)
    : QObject(parent)
{
}

ServerWorker::~ServerWorker()
{
    stop();
}

void ServerWorker::start(quint16 port)
{
    if (m_server && m_server->isListening())
        return;

    if (!m_server) {
        m_server = new QTcpServer(this);
        connect(m_server, &QTcpServer::newConnection, this, &ServerWorker::onNewConnection);
    }

    if (!m_server->listen(QHostAddress::AnyIPv4, port)) {
        emit listenFailed(m_server->errorString());
        return;
    }
    emit listening(m_server->serverPort());
}

void ServerWorker::stop()
{
    if (m_server) {
        m_server->close();
        delete m_server;
        m_server = nullptr;
    }
    const auto sessions = m_sessions.values();
    for (ClientSession *s : sessions) {
        s->socket()->disconnectFromHost();
        s->deleteLater();
    }
    m_sessions.clear();
    m_sessionIds.clear();
    emit sessionCountChanged(0);
}

void ServerWorker::onNewConnection()
{
    while (m_server && m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        auto *session = new ClientSession(socket, this);
        connect(session, &ClientSession::frameReceived, this, &ServerWorker::onFrame);
        connect(session, &ClientSession::sessionClosed, this, &ServerWorker::onSessionClosed);
        // 连接建立时尚未确定 device_id，先用对端地址占位
        m_sessionIds.insert(session, QString());
        emit sessionCountChanged(m_sessionIds.size());
        qInfo() << "柜机连接建立:" << session->peerText();
    }
}

void ServerWorker::bindSession(ClientSession *session, const QString &deviceId)
{
    const QString old = m_sessionIds.value(session);
    if (!old.isEmpty() && m_sessions.value(old) == session)
        m_sessions.remove(old);

    session->setDeviceId(deviceId);
    m_sessionIds.insert(session, deviceId);

    if (m_sessions.contains(deviceId) && m_sessions.value(deviceId) != session) {
        // 同一设备重复接入：以新连接为准，关闭旧连接
        ClientSession *dup = m_sessions.value(deviceId);
        m_sessionIds.remove(dup);
        dup->socket()->disconnectFromHost();
        dup->deleteLater();
    }

    m_sessions.insert(deviceId, session);
    emit deviceConnected(deviceId, session->peerText());
}

void ServerWorker::onFrame(ClientSession *session, const QByteArray &raw, const proto::Message &msg)
{
    if (!msg.valid) {
        emit frameLogged(QStringLiteral("RX"), session->deviceId(), QStringLiteral("invalid"),
                         raw, false);
        emit messageRejected(session->peerText(), raw, msg.error);
        return;
    }

    // 首帧确定设备标识；若同一连接上报了不同标识，先解绑旧标识再重新绑定
    const QString previous = session->deviceId();
    if (previous != msg.deviceId) {
        if (!previous.isEmpty()) {
            if (m_sessions.value(previous) == session)
                m_sessions.remove(previous);
            emit deviceDisconnected(previous);
        }
        bindSession(session, msg.deviceId);
    }

    emit frameLogged(QStringLiteral("RX"), msg.deviceId, msg.msgType, raw, true);
    emit messageReceived(msg);
}

void ServerWorker::onSessionClosed(ClientSession *session)
{
    const QString deviceId = m_sessionIds.value(session);
    m_sessionIds.remove(session);
    if (!deviceId.isEmpty() && m_sessions.value(deviceId) == session) {
        m_sessions.remove(deviceId);
        emit deviceDisconnected(deviceId);
    }
    emit sessionCountChanged(m_sessionIds.size());
    session->deleteLater();
}

void ServerWorker::sendFrame(const QString &deviceId, const QByteArray &frame)
{
    ClientSession *session = m_sessions.value(deviceId);
    if (!session || !session->isOpen()) {
        emit frameLogged(QStringLiteral("TX"), deviceId, QStringLiteral("cmd"), frame, false);
        return;
    }
    session->sendFrame(frame);
    emit frameLogged(QStringLiteral("TX"), deviceId, QStringLiteral("cmd"), frame, true);
}

void ServerWorker::closeSession(const QString &deviceId)
{
    ClientSession *session = m_sessions.value(deviceId);
    if (!session)
        return;
    session->socket()->disconnectFromHost();
}

void ServerWorker::dropAllConnections()
{
    const auto sessions = m_sessions.values();
    for (ClientSession *s : sessions) {
        if (s->isOpen())
            s->socket()->abort();
    }
}
