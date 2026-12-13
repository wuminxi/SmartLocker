#include "devicemodel.h"

#include <QBrush>
#include <QColor>
#include <QFont>

DeviceModel::DeviceModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DeviceModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_devices.size();
}

int DeviceModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DeviceModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_devices.size())
        return {};

    const DeviceRecord &d = m_devices.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColId: return d.deviceId;
        case ColLocation: return d.location;
        case ColModel: return d.model;
        case ColDoors: return QStringLiteral("%1 格").arg(d.doorCount);
        case ColStatus: return d.online ? QStringLiteral("在线") : QStringLiteral("离线");
        case ColLastSeen: return d.lastSeen.isEmpty() ? QStringLiteral("—") : d.lastSeen;
        case ColOpenedToday: return QStringLiteral("%1 次").arg(d.openedToday);
        default: break;
        }
        break;
    case Qt::TextAlignmentRole:
        if (index.column() == ColDoors || index.column() == ColOpenedToday)
            return int(Qt::AlignCenter);
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    case Qt::ForegroundRole:
        if (index.column() == ColStatus)
            return QBrush(d.online ? QColor(0x18, 0x9A, 0x5B) : QColor(0xC0, 0x39, 0x2B));
        break;
    case Qt::FontRole:
        if (index.column() == ColStatus) {
            QFont f;
            f.setBold(true);
            return f;
        }
        break;
    case DeviceIdRole:
        return d.deviceId;
    case OnlineRole:
        return d.online;
    case DoorCountRole:
        return d.doorCount;
    default:
        break;
    }
    return {};
}

QVariant DeviceModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Vertical)
        return section + 1;
    switch (section) {
    case ColId: return QStringLiteral("柜机编号");
    case ColLocation: return QStringLiteral("安装位置");
    case ColModel: return QStringLiteral("型号");
    case ColDoors: return QStringLiteral("格口数");
    case ColStatus: return QStringLiteral("状态");
    case ColLastSeen: return QStringLiteral("最后通信");
    case ColOpenedToday: return QStringLiteral("今日开柜");
    default: break;
    }
    return {};
}

void DeviceModel::setDevices(const QVector<DeviceRecord> &devices)
{
    beginResetModel();
    m_devices = devices;
    endResetModel();
}

DeviceRecord DeviceModel::deviceAt(int row) const
{
    if (row < 0 || row >= m_devices.size())
        return {};
    return m_devices.at(row);
}

DeviceRecord DeviceModel::deviceById(const QString &deviceId) const
{
    for (const DeviceRecord &d : m_devices) {
        if (d.deviceId == deviceId)
            return d;
    }
    return {};
}

QStringList DeviceModel::deviceIds() const
{
    QStringList ids;
    for (const DeviceRecord &d : m_devices)
        ids << d.deviceId;
    return ids;
}

int DeviceModel::onlineCount() const
{
    int n = 0;
    for (const DeviceRecord &d : m_devices) {
        if (d.online)
            ++n;
    }
    return n;
}

int DeviceModel::totalDoorCount() const
{
    int n = 0;
    for (const DeviceRecord &d : m_devices)
        n += d.doorCount;
    return n;
}
