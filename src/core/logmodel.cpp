#include "logmodel.h"

#include <QBrush>
#include <QColor>
#include <QFont>

LogModel::LogModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int LogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};

    const QStringList &row = m_rows.at(index.row());
    if (index.column() >= row.size())
        return {};

    const QString cell = row.at(index.column());

    switch (role) {
    case Qt::DisplayRole:
        if (index.column() == ColDirection)
            return cell == QLatin1String("RX") ? QStringLiteral("接收 ←") : QStringLiteral("发送 →");
        if (index.column() == ColRaw) {
            QString s = cell;
            s.replace(QLatin1Char('\n'), QLatin1Char(' '));
            if (s.size() > 160)
                s = s.left(160) + QStringLiteral(" …");
            return s;
        }
        return cell;
    case Qt::TextAlignmentRole:
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    case Qt::ForegroundRole:
        if (index.column() == ColResult && cell != QLatin1String("正常"))
            return QBrush(QColor(0xC0, 0x39, 0x2B));
        if (index.column() == ColDirection)
            return QBrush(cell == QLatin1String("RX") ? QColor(0x1F, 0x6F, 0xB2)
                                                      : QColor(0x18, 0x9A, 0x5B));
        break;
    case Qt::FontRole:
        if (index.column() == ColRaw) {
            QFont f(QStringLiteral("Consolas"));
            f.setStyleHint(QFont::Monospace);
            return f;
        }
        break;
    default:
        break;
    }
    return {};
}

QVariant LogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Vertical)
        return section + 1;
    switch (section) {
    case ColTime: return QStringLiteral("时间");
    case ColDirection: return QStringLiteral("方向");
    case ColDevice: return QStringLiteral("柜机");
    case ColType: return QStringLiteral("消息类型");
    case ColRaw: return QStringLiteral("原始报文");
    case ColResult: return QStringLiteral("解析");
    default: break;
    }
    return {};
}

void LogModel::setRows(const QVector<QStringList> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void LogModel::appendRow(const QStringList &row)
{
    beginInsertRows(QModelIndex(), 0, 0);
    m_rows.prepend(row);
    // 内存中最多保留 1000 条，避免长时间运行占用过高
    if (m_rows.size() > 1000)
        m_rows.removeLast();
    endInsertRows();
}

QStringList LogModel::rowAt(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return {};
    return m_rows.at(row);
}

void LogModel::clear()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
}
