#ifndef COMMANDMODEL_H
#define COMMANDMODEL_H

#include <QAbstractTableModel>
#include <QVector>

#include "database.h"

// 命令记录模型：展示开柜命令的下发、重试与最终状态
class CommandModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { ColTime = 0, ColDevice, ColDoor, ColCommand, ColSeq, ColStatus, ColRetries, ColumnCount };

    explicit CommandModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setCommands(const QVector<CommandRecord> &list);
    void prependCommand(const CommandRecord &rec);
    void updateStatus(qint64 id, const QString &status, int retries);
    void clear();
    bool containsCommand(qint64 id) const;
    CommandRecord commandAt(int row) const;

    static QString statusText(const QString &status);

private:
    QVector<CommandRecord> m_list;
};

#endif // COMMANDMODEL_H
