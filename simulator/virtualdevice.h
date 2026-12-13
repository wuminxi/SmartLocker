#ifndef VIRTUALDEVICE_H
#define VIRTUALDEVICE_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

#include "core/protocol.h"

class QTcpSocket;
class QTimer;

// 一台虚拟柜机：真实 TCP 连接监控端，按协议上报注册/心跳/状态/门事件，
// 并响应主机下发的开柜命令。支持延迟、丢包、门卡死、无应答、离线等故障注入。
class VirtualDevice : public QObject
{
    Q_OBJECT
public:
    struct Door
    {
        int no = 0;
        QString state = QStringLiteral("idle");
        QString code;
    };

    VirtualDevice(const QString &deviceId, const QString &model, const QString &location,
                  int doorCount, QObject *parent = nullptr);

    QString deviceId() const { return m_deviceId; }
    QString location() const { return m_location; }
    QString model() const { return m_model; }
    int doorCount() const { return m_doors.size(); }
    QVector<Door> doors() const { return m_doors; }
    bool isConnected() const;

    // 故障注入参数
    void setLatencyMs(int ms) { m_latencyMs = ms; }
    int latencyMs() const { return m_latencyMs; }
    void setPacketLossPercent(int percent) { m_lossPercent = percent; }
    int packetLossPercent() const { return m_lossPercent; }
    void setDoorJammed(int doorNo, bool jammed);
    bool isDoorJammed(int doorNo) const { return m_jammed.contains(doorNo); }
    void setIgnoreCommands(bool ignore) { m_ignoreCommands = ignore; }
    bool ignoreCommands() const { return m_ignoreCommands; }
    void setOnlineMode(bool online) { m_onlineMode = online; }

public slots:
    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    void putParcel(int doorNo);      // 模拟放入包裹（格口变为占用）
    void takeParcel(int doorNo);     // 模拟取出包裹
    void toggleDoorState(int doorNo);

signals:
    void logMessage(const QString &deviceId, const QString &direction, const QString &text);
    void stateChanged(const QString &deviceId);
    void connectionChanged(const QString &deviceId, bool connected);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void sendHeartbeat();
    void sendStatusReport();

private:
    void sendJson(const QByteArray &frame);
    void handleCommand(const proto::Message &msg);
    void sendAck(qint64 cmdSeq, const QString &command, int doorNo, const QString &result,
                 const QString &code, const QString &message);
    Door *doorAt(int doorNo);
    QJsonArray doorsToJson() const;

    QString m_deviceId;
    QString m_model;
    QString m_location;
    QVector<Door> m_doors;
    QTcpSocket *m_socket = nullptr;
    QTimer *m_heartbeatTimer = nullptr;
    QTimer *m_reportTimer = nullptr;
    QByteArray m_buffer;

    qint64 m_seq = 0;
    int m_latencyMs = 0;
    int m_lossPercent = 0;
    bool m_ignoreCommands = false;
    bool m_onlineMode = true;
    QSet<int> m_jammed;
};

#endif // VIRTUALDEVICE_H
