#include "lockermodel.h"

#include <QBrush>
#include <QColor>
#include <QFont>

namespace {
QColor stateColor(const QString &state)
{
    if (state == QLatin1String(proto::door::Occupied))
        return QColor(0x1F, 0x6F, 0xB2);
    if (state == QLatin1String(proto::door::Open))
        return QColor(0xE1, 0x8A, 0x00);
    if (state == QLatin1String(proto::door::Fault))
        return QColor(0xC0, 0x39, 0x2B);
    return QColor(0x2E, 0x3A, 0x45);
}
}

LockerModel::LockerModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int LockerModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_doors.size();
}

int LockerModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant LockerModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_doors.size())
        return {};

    const DoorRecord &d = m_doors.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColDoor: return QStringLiteral("%1 号格口").arg(d.doorNo);
        case ColState: return proto::doorStateText(d.state);
        case ColParcel: return d.parcelCode.isEmpty() ? QStringLiteral("—") : d.parcelCode;
        case ColNote: return d.note.isEmpty() ? QStringLiteral("—") : d.note;
        case ColUpdated: return d.updatedAt;
        default: break;
        }
        break;
    case Qt::TextAlignmentRole:
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    case Qt::ForegroundRole:
        if (index.column() == ColState)
            return QBrush(stateColor(d.state));
        break;
    case Qt::FontRole:
        if (index.column() == ColState) {
            QFont f;
            f.setBold(true);
            return f;
        }
        break;
    case DoorNoRole:
        return d.doorNo;
    case StateRole:
        return d.state;
    case ParcelRole:
        return d.parcelCode;
    default:
        break;
    }
    return {};
}

QVariant LockerModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Vertical)
        return section + 1;
    switch (section) {
    case ColDoor: return QStringLiteral("格口");
    case ColState: return QStringLiteral("状态");
    case ColParcel: return QStringLiteral("取件码");
    case ColNote: return QStringLiteral("包裹备注");
    case ColUpdated: return QStringLiteral("更新时间");
    default: break;
    }
    return {};
}

void LockerModel::setDoors(const QVector<DoorRecord> &doors)
{
    beginResetModel();
    m_doors = doors;
    endResetModel();
}

DoorRecord LockerModel::doorAt(int row) const
{
    if (row < 0 || row >= m_doors.size())
        return {};
    return m_doors.at(row);
}

int LockerModel::countByState(const QString &state) const
{
    int n = 0;
    for (const DoorRecord &d : m_doors) {
        if (d.state == state)
            ++n;
    }
    return n;
}
