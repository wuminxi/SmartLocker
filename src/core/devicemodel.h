#ifndef DEVICEMODEL_H
#define DEVICEMODEL_H

#include <QAbstractTableModel>
#include <QVector>

#include "database.h"

// 柜机列表模型：驱动主界面与总览页的 QTableView
class DeviceModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { ColId = 0, ColLocation, ColModel, ColDoors, ColStatus, ColLastSeen, ColOpenedToday, ColumnCount };
    enum Roles { DeviceIdRole = Qt::UserRole + 1, OnlineRole, DoorCountRole };

    explicit DeviceModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setDevices(const QVector<DeviceRecord> &devices);
    DeviceRecord deviceAt(int row) const;
    DeviceRecord deviceById(const QString &deviceId) const;
    QStringList deviceIds() const;
    int onlineCount() const;
    int totalDoorCount() const;

private:
    QVector<DeviceRecord> m_devices;
};

#endif // DEVICEMODEL_H
