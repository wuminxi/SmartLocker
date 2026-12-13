#ifndef PAGELOGS_H
#define PAGELOGS_H

#include <QWidget>

class LogModel;
class Database;
class QComboBox;
class QLabel;
class QLineEdit;
class QTableView;
class QTextEdit;

// 通信日志页：收发报文留证，支持方向筛选、关键字检索与原始报文查看
class LogsPage : public QWidget
{
    Q_OBJECT
public:
    LogsPage(Database *db, LogModel *logModel, QWidget *parent = nullptr);

public slots:
    void reload();
    void appendLog(const QString &direction, const QString &deviceId, const QString &msgType,
                   const QByteArray &raw, bool ok);

signals:
    void toastRequested(const QString &message, const QString &level);

private slots:
    void onRowSelected(const QModelIndex &current, const QModelIndex &previous);
    void onFilterChanged();
    void onClearView();

private:
    bool matchesFilter(const QString &direction, const QString &text) const;

    Database *m_db = nullptr;
    LogModel *m_logModel = nullptr;
    QComboBox *m_directionFilter = nullptr;
    QLineEdit *m_keyword = nullptr;
    QLabel *m_summary = nullptr;
    QTableView *m_table = nullptr;
    QTextEdit *m_rawView = nullptr;
    bool m_autoScroll = true;
};

#endif // PAGELOGS_H
