#ifndef SIMULATORWINDOW_H
#define SIMULATORWINDOW_H

#include <QHash>
#include <QMainWindow>

class VirtualDevice;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QWidget;

// 柜机模拟器主窗口：管理多台虚拟柜机、驱动格口状态并注入通信故障
class SimulatorWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit SimulatorWindow(QWidget *parent = nullptr);

    // 供启动参数/配置文件调用：预设服务器地址并立即连接全部虚拟柜机
    void setServer(const QString &host, quint16 port);
    void connectAllNow();

private slots:
    void onAddDevice();
    void onRemoveDevice();
    void onConnectAll();
    void onDisconnectAll();
    void onDeviceSelectionChanged();
    void onDoorClicked();
    void onApplyFaults();
    void onToggleJammed();
    void onAppendLog(const QString &deviceId, const QString &direction, const QString &text);
    void onDeviceStateChanged(const QString &deviceId);
    void onConnectionChanged(const QString &deviceId, bool connected);

private:
    void rebuildDoorGrid();
    void refreshDeviceList();
    VirtualDevice *currentDevice() const;

    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QListWidget *m_deviceList = nullptr;
    QLabel *m_deviceInfo = nullptr;
    QWidget *m_gridHost = nullptr;
    QGridLayout *m_gridLayout = nullptr;
    QHash<int, QPushButton *> m_doorButtons;

    QSpinBox *m_latencySpin = nullptr;
    QSpinBox *m_lossSpin = nullptr;
    QCheckBox *m_ignoreCmdCheck = nullptr;
    QComboBox *m_jamCombo = nullptr;
    QPushButton *m_jamButton = nullptr;

    QPlainTextEdit *m_log = nullptr;
    QVector<VirtualDevice *> m_devices;
    int m_deviceCounter = 0;
};

#endif // SIMULATORWINDOW_H
