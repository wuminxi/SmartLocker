#ifndef PAGELOCKERS_H
#define PAGELOCKERS_H

#include <QHash>
#include <QWidget>

#include "database.h"

class LockerService;
class DeviceModel;
class LockerModel;
class QLabel;
class QPushButton;
class QTableView;
class QGridLayout;
class QLineEdit;

// 柜机与格口页：柜机列表 + 格口状态网格 + 格口明细表 + 存件/开柜/释放操作
class LockersPage : public QWidget
{
    Q_OBJECT
public:
    LockersPage(LockerService *service, DeviceModel *deviceModel, LockerModel *lockerModel,
                QWidget *parent = nullptr);

public slots:
    void refreshDeviceList();
    void refreshSelectedDevice();

signals:
    void toastRequested(const QString &message, const QString &level);

private slots:
    void onDeviceSelectionChanged();
    void onDoorsChanged(const QString &deviceId);
    void onDoorButtonClicked();
    void onStoreParcel();
    void onOpenDoor();
    void onReleaseDoor();
    void onSyncStatus();
    void onLockerRowClicked(const QModelIndex &index);

private:
    void rebuildDoorGrid(const QString &deviceId);
    void updateDoorButtons();
    void updateInfoBar();
    int selectedDoorNo() const;

    LockerService *m_service = nullptr;
    DeviceModel *m_deviceModel = nullptr;
    LockerModel *m_lockerModel = nullptr;

    QTableView *m_deviceTable = nullptr;
    QTableView *m_doorTable = nullptr;
    QWidget *m_gridHost = nullptr;
    QGridLayout *m_gridLayout = nullptr;
    QHash<int, QPushButton *> m_doorButtons;
    QString m_currentDevice;
    int m_currentDoor = 0;

    QLabel *m_infoTitle = nullptr;
    QLabel *m_infoSub = nullptr;
    QLabel *m_pillOnline = nullptr;
    QLabel *m_pillIdle = nullptr;
    QLabel *m_pillOccupied = nullptr;
    QLabel *m_pillFault = nullptr;
    QLabel *m_selectionLabel = nullptr;

    QPushButton *m_btnStore = nullptr;
    QPushButton *m_btnOpen = nullptr;
    QPushButton *m_btnRelease = nullptr;
    QPushButton *m_btnSync = nullptr;

    QString m_gridKey;
};

#endif // PAGELOCKERS_H
