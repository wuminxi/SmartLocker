#ifndef LOCKERMODEL_H
#define LOCKERMODEL_H

#include <QAbstractTableModel>
#include <QVector>

#include "database.h"

// 格口明细模型：驱动柜机详情页的格口明细表
class LockerModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { ColDoor = 0, ColState, ColParcel, ColNote, ColUpdated, ColumnCount };
    enum Roles { DoorNoRole = Qt::UserRole + 1, StateRole, ParcelRole };

    explicit LockerModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setDoors(const QVector<DoorRecord> &doors);
    void setDeviceId(const QString &deviceId) { m_deviceId = deviceId; }
    QVector<DoorRecord> doors() const { return m_doors; }
    DoorRecord doorAt(int row) const;

    int countByState(const QString &state) const;

private:
    QVector<DoorRecord> m_doors;
    QString m_deviceId;
};

#endif // LOCKERMODEL_H
