#ifndef CLIENTSESSION_H
#define CLIENTSESSION_H

#include <QByteArray>
#include <QObject>
#include <QString>

#include "protocol.h"

class QTcpSocket;

// 单个柜机连接的会话对象：负责拆帧、校验与发送，位于通信工作线程内。
class ClientSession : public QObject
{
    Q_OBJECT
public:
    explicit ClientSession(QTcpSocket *socket, QObject *parent = nullptr);

    QTcpSocket *socket() const { return m_socket; }
    QString peerText() const;
    QString deviceId() const { return m_deviceId; }
    void setDeviceId(const QString &id) { m_deviceId = id; }
    bool isOpen() const;

    void sendFrame(const QByteArray &frame);

signals:
    void frameReceived(ClientSession *self, const QByteArray &raw, const proto::Message &msg);
    void sessionClosed(ClientSession *self);

private slots:
    void onReadyRead();
    void onDisconnected();

private:
    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    QString m_deviceId;
};

#endif // CLIENTSESSION_H
