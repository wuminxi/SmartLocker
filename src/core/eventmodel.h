#ifndef EVENTMODEL_H
#define EVENTMODEL_H

#include <QAbstractTableModel>
#include <QVector>

#include "database.h"

// 事件与告警模型：按等级着色，支持确认状态展示
class EventModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { ColTime = 0, ColLevel, ColDevice, ColDoor, ColType, ColMessage, ColAcked, ColumnCount };
    enum Roles { IdRole = Qt::UserRole + 1, LevelRole, AckedRole, DoorNoRole };

    explicit EventModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setEvents(const QVector<EventRecord> &events);
    void appendEvent(const EventRecord &e);
    void markAcked(qint64 id);
    EventRecord eventAt(int row) const;
    int unackedCount() const;

    static QString levelText(const QString &level);
    static QString typeText(const QString &type);

private:
    QVector<EventRecord> m_events;
};

#endif // EVENTMODEL_H
