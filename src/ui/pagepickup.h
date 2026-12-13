#ifndef PAGEPICKUP_H
#define PAGEPICKUP_H

#include <QWidget>

class LockerService;
class CommandModel;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;
class QStandardItemModel;

// 取件开柜页：取件码校验 → 开柜命令下发 → 应答结果回显
class PickupPage : public QWidget
{
    Q_OBJECT
public:
    PickupPage(LockerService *service, CommandModel *commandModel, QWidget *parent = nullptr);

    // 用给定取件码走一遍校验与开柜，用于生成报告证据图
    void pickupCode(const QString &code);

signals:
    void toastRequested(const QString &message, const QString &level);

private slots:
    void onVerify();
    void onOpen();
    void onCommandUpdated(qint64 commandId, const QString &status);
    void refreshParcels();

private:
    void setResult(const QString &title, const QString &detail, const QString &level);
    void resetResult();

    LockerService *m_service = nullptr;
    CommandModel *m_commandModel = nullptr;
    QLineEdit *m_codeInput = nullptr;
    QLabel *m_resultTitle = nullptr;
    QLabel *m_resultDetail = nullptr;
    QLabel *m_stepLabel = nullptr;
    QPushButton *m_btnVerify = nullptr;
    QPushButton *m_btnOpen = nullptr;
    QTableView *m_commandTable = nullptr;
    QTableView *m_parcelTable = nullptr;
    QStandardItemModel *m_parcelModel = nullptr;

    QString m_verifiedDevice;
    int m_verifiedDoor = 0;
    int m_lastDoorNo = 0;   // 最近一次下发命令的格口号，用于应答结果回显
};

#endif // PAGEPICKUP_H
