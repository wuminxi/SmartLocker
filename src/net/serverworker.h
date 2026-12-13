#ifndef SERVERWORKER_H
#define SERVERWORKER_H

#include <QHash>
#include <QObject>
#include <QString>

#include "protocol.h"

class QTcpServer;
class QTcpSocket;
class ClientSession;

// TCP 服务端工作对象，运行在独立 QThread 中：
// 负责监听、接受连接、拆帧、维护 device_id 与连接的映射，并把解析结果以信号交给主线程。
class ServerWorker : public QObject
{
    Q_OBJECT
public:
    explicit ServerWorker(QObject *parent = nullptr);
    ~ServerWorker() override;

public slots:
    void start(quint16 port);
    void stop();
    void sendFrame(const QString &deviceId, const QByteArray &frame);
    void closeSession(const QString &deviceId);
    void dropAllConnections();

signals:
    void listening(quint16 port);
    void listenFailed(const QString &reason);
    void messageReceived(const proto::Message &msg);
    void messageRejected(const QString &peer, const QByteArray &raw, const QString &reason);
    void deviceConnected(const QString &deviceId, const QString &peer);
    void deviceDisconnected(const QString &deviceId);
    void frameLogged(const QString &direction, const QString &deviceId,
                     const QString &msgType, const QByteArray &raw, bool ok);
    void sessionCountChanged(int count);

private slots:
    void onNewConnection();
    void onFrame(ClientSession *session, const QByteArray &raw, const proto::Message &msg);
    void onSessionClosed(ClientSession *session);

private:
    void bindSession(ClientSession *session, const QString &deviceId);

    QTcpServer *m_server = nullptr;
    QHash<QString, ClientSession *> m_sessions;   // device_id -> session
    QHash<ClientSession *, QString> m_sessionIds; // session -> device_id
};

#endif // SERVERWORKER_H
