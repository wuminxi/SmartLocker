#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QThread>

#include "core/database.h"

class LockerService;
class ServerWorker;
class DeviceModel;
class LockerModel;
class EventModel;
class LogModel;
class CommandModel;

class DashboardPage;
class LockersPage;
class PickupPage;
class EventsPage;
class LogsPage;
class StatsPage;

class QLabel;
class QListWidget;
class QStackedWidget;
class QTimer;

// 主窗口：负责装配数据层、通信层与六个页面，并统一处理跨页面通知
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // 依次切换导航页并导出窗口截图，用于课程设计报告的证据图
    QStringList exportPageShots(const QString &dir);
    // 用指定取件码走一遍校验与开柜，便于截图呈现命令应答链路
    void runPickupDemo(const QString &code);
    // 业务服务入口（仅供截图/自检工具造数据使用）
    LockerService *service() const { return m_service; }

signals:
    void frameLogged(const QString &direction, const QString &deviceId, const QString &msgType,
                     const QByteArray &raw, bool ok);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onNavChanged(int index);
    void onDevicesChanged();
    void onEventRaised(const EventRecord &event);
    void onListening(quint16 port);
    void onListenFailed(const QString &reason);
    void onFrameForLog(const QString &direction, const QString &deviceId, const QString &msgType,
                       const QByteArray &raw, bool ok);
    void showToast(const QString &message, const QString &level);
    void refreshPills();
    void tickClock();

private:
    void setupUi();
    void setupService();
    void shutdown();
    // 导航图标跟随选中态换色（选中白、其余灰蓝）
    void updateNavIcons();

    QThread m_workerThread;
    ServerWorker *m_worker = nullptr;
    Database m_db;
    LockerService *m_service = nullptr;

    DeviceModel *m_deviceModel = nullptr;
    LockerModel *m_lockerModel = nullptr;
    EventModel *m_eventModel = nullptr;
    LogModel *m_logModel = nullptr;
    CommandModel *m_commandModel = nullptr;

    QListWidget *m_nav = nullptr;
    QStackedWidget *m_stack = nullptr;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_pageSub = nullptr;
    QLabel *m_pillPort = nullptr;
    QLabel *m_pillOnline = nullptr;
    QLabel *m_pillAlert = nullptr;
    QLabel *m_pillClock = nullptr;
    QLabel *m_toast = nullptr;
    QTimer *m_toastTimer = nullptr;
    QTimer *m_clockTimer = nullptr;

    DashboardPage *m_dashboardPage = nullptr;
    LockersPage *m_lockersPage = nullptr;
    PickupPage *m_pickupPage = nullptr;
    EventsPage *m_eventsPage = nullptr;
    LogsPage *m_logsPage = nullptr;
    StatsPage *m_statsPage = nullptr;

    quint16 m_port = 9100;
};

#endif // MAINWINDOW_H
