#ifndef PAGEDASHBOARD_H
#define PAGEDASHBOARD_H

#include <QWidget>

#include "database.h"

class QFrame;
class LockerService;
class DeviceModel;
class EventModel;
class QLabel;
class QListWidget;
class QTableView;

// 运行总览页：关键指标卡片、柜机状态总表、最近事件流
class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    DashboardPage(LockerService *service, DeviceModel *deviceModel, EventModel *eventModel,
                  QWidget *parent = nullptr);

public slots:
    void refreshAll();
    void appendEvent(const EventRecord &event);

signals:
    void jumpToLockersRequested();

private:
    QFrame *createStatCard(const QString &iconName, const QString &iconColor, const QString &tint,
                           const QString &label, const QString &hint, QLabel **valueLabel);

    LockerService *m_service = nullptr;
    DeviceModel *m_deviceModel = nullptr;
    EventModel *m_eventModel = nullptr;

    QLabel *m_onlineValue = nullptr;
    QLabel *m_doorValue = nullptr;
    QLabel *m_occupiedValue = nullptr;
    QLabel *m_todayValue = nullptr;
    QLabel *m_alertValue = nullptr;
    QTableView *m_deviceTable = nullptr;
    QListWidget *m_eventList = nullptr;
};

#endif // PAGEDASHBOARD_H
