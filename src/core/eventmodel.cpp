#include "eventmodel.h"

#include <QBrush>
#include <QColor>
#include <QFont>

EventModel::EventModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int EventModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_events.size();
}

int EventModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant EventModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_events.size())
        return {};

    const EventRecord &e = m_events.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColTime: return e.ts;
        case ColLevel: return levelText(e.level);
        case ColDevice: return e.deviceId;
        case ColDoor: return e.doorNo > 0 ? QStringLiteral("%1 号").arg(e.doorNo) : QStringLiteral("—");
        case ColType: return typeText(e.type);
        case ColMessage: return e.message;
        case ColAcked:
            // 提示级事件只做留痕，无需人工确认，避免与「待确认告警」统计口径冲突
            if (e.level == QLatin1String("info"))
                return QStringLiteral("—");
            return e.acked ? QStringLiteral("已确认") : QStringLiteral("待确认");
        default: break;
        }
        break;
    case Qt::TextAlignmentRole:
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    case Qt::ForegroundRole:
        if (e.level == QLatin1String("critical"))
            return QBrush(QColor(0xC0, 0x39, 0x2B));
        if (e.level == QLatin1String("warning"))
            return QBrush(QColor(0xB9, 0x77, 0x0B));
        break;
    case Qt::FontRole:
        if (!e.acked && e.level != QLatin1String("info")) {
            QFont f;
            f.setBold(true);
            return f;
        }
        break;
    case IdRole:
        return e.id;
    case LevelRole:
        return e.level;
    case AckedRole:
        return e.acked;
    case DoorNoRole:
        return e.doorNo;
    default:
        break;
    }
    return {};
}

QVariant EventModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Vertical)
        return section + 1;
    switch (section) {
    case ColTime: return QStringLiteral("时间");
    case ColLevel: return QStringLiteral("等级");
    case ColDevice: return QStringLiteral("柜机");
    case ColDoor: return QStringLiteral("格口");
    case ColType: return QStringLiteral("事件类型");
    case ColMessage: return QStringLiteral("描述");
    case ColAcked: return QStringLiteral("确认状态");
    default: break;
    }
    return {};
}

void EventModel::setEvents(const QVector<EventRecord> &events)
{
    beginResetModel();
    m_events = events;
    endResetModel();
}

void EventModel::appendEvent(const EventRecord &e)
{
    beginInsertRows(QModelIndex(), 0, 0);
    m_events.prepend(e);
    endInsertRows();
}

void EventModel::markAcked(qint64 id)
{
    for (int i = 0; i < m_events.size(); ++i) {
        if (m_events[i].id == id) {
            m_events[i].acked = true;
            const QModelIndex idx = index(i, ColAcked);
            emit dataChanged(idx, idx);
            break;
        }
    }
}

EventRecord EventModel::eventAt(int row) const
{
    if (row < 0 || row >= m_events.size())
        return {};
    return m_events.at(row);
}

int EventModel::unackedCount() const
{
    int n = 0;
    for (const EventRecord &e : m_events) {
        if (!e.acked && e.level != QLatin1String("info"))
            ++n;
    }
    return n;
}

QString EventModel::levelText(const QString &level)
{
    if (level == QLatin1String("critical"))
        return QStringLiteral("严重");
    if (level == QLatin1String("warning"))
        return QStringLiteral("警告");
    return QStringLiteral("提示");
}

QString EventModel::typeText(const QString &type)
{
    static const QHash<QString, QString> map{
        {QStringLiteral("door_opened"), QStringLiteral("柜门开启")},
        {QStringLiteral("door_closed"), QStringLiteral("柜门关闭")},
        {QStringLiteral("door_jammed"), QStringLiteral("柜门卡阻")},
        {QStringLiteral("door_timeout"), QStringLiteral("柜门未关闭")},
        {QStringLiteral("cmd_timeout"), QStringLiteral("命令超时")},
        {QStringLiteral("cmd_failed"), QStringLiteral("命令失败")},
        {QStringLiteral("device_online"), QStringLiteral("设备上线")},
        {QStringLiteral("device_offline"), QStringLiteral("设备离线")},
        {QStringLiteral("invalid_message"), QStringLiteral("非法报文")},
        {QStringLiteral("parcel_in"), QStringLiteral("包裹存入")},
        {QStringLiteral("parcel_out"), QStringLiteral("包裹取走")},
    };
    return map.value(type, type);
}
