#ifndef PAGEEVENTS_H
#define PAGEEVENTS_H

#include <QWidget>

#include "database.h"

class LockerService;
class EventModel;
class DeviceModel;
class Database;
class QComboBox;
class QLabel;
class QTableView;

// 事件告警页：按等级/柜机筛选、确认告警、导出 CSV
class EventsPage : public QWidget
{
    Q_OBJECT
public:
    EventsPage(LockerService *service, Database *db, EventModel *eventModel,
               DeviceModel *deviceModel, QWidget *parent = nullptr);

public slots:
    void reload();
    void onEventRaised(const EventRecord &event);
    void refreshDeviceFilter();

signals:
    void toastRequested(const QString &message, const QString &level);

private slots:
    void onAcknowledge();
    void onExportCsv();
    void onFilterChanged();

private:
    LockerService *m_service = nullptr;
    Database *m_db = nullptr;
    EventModel *m_eventModel = nullptr;
    DeviceModel *m_deviceModel = nullptr;

    QComboBox *m_levelFilter = nullptr;
    QComboBox *m_deviceFilter = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QTableView *m_table = nullptr;
};

#endif // PAGEEVENTS_H
