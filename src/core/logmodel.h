#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <QAbstractTableModel>
#include <QStringList>
#include <QVector>

// 通信日志模型：原始报文留证，区分收发方向与合法性
class LogModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { ColTime = 0, ColDirection, ColDevice, ColType, ColRaw, ColResult, ColumnCount };

    explicit LogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setRows(const QVector<QStringList> &rows);
    void appendRow(const QStringList &row);
    QStringList rowAt(int row) const;
    void clear();

private:
    QVector<QStringList> m_rows;
};

#endif // LOGMODEL_H
