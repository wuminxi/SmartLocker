#include "commandmodel.h"

#include <QBrush>
#include <QColor>
#include <QFont>

CommandModel::CommandModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int CommandModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_list.size();
}

int CommandModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant CommandModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_list.size())
        return {};

    const CommandRecord &c = m_list.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColTime: return c.ts;
        case ColDevice: return c.deviceId;
        case ColDoor: return QStringLiteral("%1 号").arg(c.doorNo);
        case ColCommand: return c.command == QLatin1String("open_door")
                                    ? QStringLiteral("开柜") : QStringLiteral("同步状态");
        case ColSeq: return QString::number(c.seq);
        case ColStatus: return statusText(c.status);
        case ColRetries: return QString::number(c.retries);
        default: break;
        }
        break;
    case Qt::TextAlignmentRole:
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    case Qt::ForegroundRole:
        if (c.status == QLatin1String("ok"))
            return QBrush(QColor(0x18, 0x9A, 0x5B));
        if (c.status == QLatin1String("failed") || c.status == QLatin1String("timeout"))
            return QBrush(QColor(0xC0, 0x39, 0x2B));
        if (c.status == QLatin1String("pending") || c.status == QLatin1String("retry"))
            return QBrush(QColor(0xB9, 0x77, 0x0B));
        break;
    default:
        break;
    }
    return {};
}

QVariant CommandModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Vertical)
        return section + 1;
    switch (section) {
    case ColTime: return QStringLiteral("时间");
    case ColDevice: return QStringLiteral("柜机");
    case ColDoor: return QStringLiteral("格口");
    case ColCommand: return QStringLiteral("命令");
    case ColSeq: return QStringLiteral("命令序号");
    case ColStatus: return QStringLiteral("状态");
    case ColRetries: return QStringLiteral("重试次数");
    default: break;
    }
    return {};
}

void CommandModel::setCommands(const QVector<CommandRecord> &list)
{
    beginResetModel();
    m_list = list;
    endResetModel();
}

void CommandModel::prependCommand(const CommandRecord &rec)
{
    beginInsertRows(QModelIndex(), 0, 0);
    m_list.prepend(rec);
    if (m_list.size() > 200)
        m_list.removeLast();
    endInsertRows();
}

void CommandModel::updateStatus(qint64 id, const QString &status, int retries)
{
    for (int i = 0; i < m_list.size(); ++i) {
        if (m_list[i].id == id) {
            m_list[i].status = status;
            m_list[i].retries = retries;
            emit dataChanged(index(i, ColStatus), index(i, ColRetries));
            return;
        }
    }
}

void CommandModel::clear()
{
    beginResetModel();
    m_list.clear();
    endResetModel();
}

bool CommandModel::containsCommand(qint64 id) const
{
    for (const CommandRecord &r : m_list) {
        if (r.id == id)
            return true;
    }
    return false;
}

CommandRecord CommandModel::commandAt(int row) const
{
    if (row < 0 || row >= m_list.size())
        return CommandRecord();
    return m_list.at(row);
}

QString CommandModel::statusText(const QString &status)
{
    if (status == QLatin1String("pending"))
        return QStringLiteral("待应答");
    if (status == QLatin1String("retry"))
        return QStringLiteral("重试中");
    if (status == QLatin1String("ok"))
        return QStringLiteral("成功");
    if (status == QLatin1String("failed"))
        return QStringLiteral("失败");
    if (status == QLatin1String("timeout"))
        return QStringLiteral("超时");
    return status;
}
