#include "clientsession.h"

#include <QTcpSocket>

namespace {
constexpr int kMaxFrameBytes = 64 * 1024;   // 单帧上限 64KB，防止异常报文撑爆内存
}

ClientSession::ClientSession(QTcpSocket *socket, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
{
    m_socket->setParent(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientSession::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientSession::onDisconnected);
}

QString ClientSession::peerText() const
{
    if (!m_socket)
        return {};
    return QStringLiteral("%1:%2").arg(m_socket->peerAddress().toString()).arg(m_socket->peerPort());
}

bool ClientSession::isOpen() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}

void ClientSession::sendFrame(const QByteArray &frame)
{
    if (!isOpen())
        return;
    m_socket->write(frame);
    m_socket->flush();
}

void ClientSession::onReadyRead()
{
    m_buffer.append(m_socket->readAll());

    if (m_buffer.size() > kMaxFrameBytes) {
        // 超长无分隔符，直接丢弃并上报非法报文，避免缓冲区无限增长
        proto::Message bad;
        bad.raw = m_buffer.left(512);
        bad.error = QStringLiteral("报文超过 %1 字节上限，已丢弃").arg(kMaxFrameBytes);
        m_buffer.clear();
        emit frameReceived(this, bad.raw, bad);
        return;
    }

    while (true) {
        const int idx = m_buffer.indexOf('\n');
        if (idx < 0)
            break;

        QByteArray frame = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);
        if (frame.endsWith('\r'))
            frame.chop(1);
        if (frame.trimmed().isEmpty())
            continue;

        const proto::Message msg = proto::parse(frame);
        emit frameReceived(this, frame, msg);
    }
}

void ClientSession::onDisconnected()
{
    emit sessionClosed(this);
}
