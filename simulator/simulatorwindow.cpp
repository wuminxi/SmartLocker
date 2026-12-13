#include "simulatorwindow.h"

#include "virtualdevice.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QVBoxLayout>

SimulatorWindow::SimulatorWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智能快递柜模拟器 · LockerSimulator"));
    resize(1180, 760);

    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    // ---- 顶部连接栏 ----
    auto *topBar = new QHBoxLayout;
    topBar->addWidget(new QLabel(QStringLiteral("服务器地址"), central));
    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), central);
    m_hostEdit->setFixedWidth(130);
    topBar->addWidget(m_hostEdit);

    topBar->addWidget(new QLabel(QStringLiteral("端口"), central));
    m_portSpin = new QSpinBox(central);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(9100);
    m_portSpin->setFixedWidth(90);
    topBar->addWidget(m_portSpin);

    auto *btnConnect = new QPushButton(QStringLiteral("全部连接"), central);
    btnConnect->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1F6FB2;color:white;border-radius:6px;padding:6px 14px;font-weight:600;}"));
    auto *btnDisconnect = new QPushButton(QStringLiteral("全部断开"), central);
    topBar->addWidget(btnConnect);
    topBar->addWidget(btnDisconnect);
    topBar->addStretch();

    auto *btnAdd = new QPushButton(QStringLiteral("＋ 添加柜机"), central);
    auto *btnRemove = new QPushButton(QStringLiteral("移除选中"), central);
    topBar->addWidget(btnAdd);
    topBar->addWidget(btnRemove);
    root->addLayout(topBar);

    // ---- 主体 ----
    auto *splitter = new QSplitter(Qt::Horizontal, central);

    auto *leftBox = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(leftBox);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(new QLabel(QStringLiteral("虚拟柜机列表"), leftBox));
    m_deviceList = new QListWidget(leftBox);
    leftLayout->addWidget(m_deviceList, 1);
    splitter->addWidget(leftBox);

    auto *rightBox = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(rightBox);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);

    m_deviceInfo = new QLabel(QStringLiteral("未选择柜机"), rightBox);
    m_deviceInfo->setStyleSheet(QStringLiteral("font-weight:600;font-size:14px;"));
    rightLayout->addWidget(m_deviceInfo);

    auto *gridGroup = new QGroupBox(QStringLiteral("格口状态（点击格口可切换占用/空闲）"), rightBox);
    m_gridHost = new QWidget(gridGroup);
    m_gridLayout = new QGridLayout(m_gridHost);
    m_gridLayout->setSpacing(6);
    auto *gridOuter = new QVBoxLayout(gridGroup);
    gridOuter->addWidget(m_gridHost);
    rightLayout->addWidget(gridGroup, 3);

    // ---- 故障注入 ----
    auto *faultGroup = new QGroupBox(QStringLiteral("故障注入"), rightBox);
    auto *faultLayout = new QHBoxLayout(faultGroup);
    faultLayout->addWidget(new QLabel(QStringLiteral("网络延迟(ms)")));
    m_latencySpin = new QSpinBox;
    m_latencySpin->setRange(0, 8000);
    m_latencySpin->setSingleStep(200);
    faultLayout->addWidget(m_latencySpin);

    faultLayout->addWidget(new QLabel(QStringLiteral("丢包率(%)")));
    m_lossSpin = new QSpinBox;
    m_lossSpin->setRange(0, 100);
    faultLayout->addWidget(m_lossSpin);

    m_ignoreCmdCheck = new QCheckBox(QStringLiteral("忽略开柜命令（测超时重试）"));
    faultLayout->addWidget(m_ignoreCmdCheck);

    faultLayout->addWidget(new QLabel(QStringLiteral("卡阻格口")));
    m_jamCombo = new QComboBox;
    m_jamCombo->setMinimumWidth(80);
    faultLayout->addWidget(m_jamCombo);
    m_jamButton = new QPushButton(QStringLiteral("注入/恢复"));
    faultLayout->addWidget(m_jamButton);
    faultLayout->addStretch();

    auto *btnApply = new QPushButton(QStringLiteral("应用参数"));
    faultLayout->addWidget(btnApply);
    rightLayout->addWidget(faultGroup);

    auto *logGroup = new QGroupBox(QStringLiteral("收发日志"), rightBox);
    auto *logLayout = new QVBoxLayout(logGroup);
    m_log = new QPlainTextEdit(logGroup);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(2000);
    m_log->setStyleSheet(QStringLiteral(
        "background:#0F1A28;color:#D7E3F1;font-family:Consolas;font-size:12px;border-radius:6px;"));
    logLayout->addWidget(m_log);
    rightLayout->addWidget(logGroup, 2);

    splitter->addWidget(rightBox);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 7);
    splitter->setSizes({210, 1130});
    root->addWidget(splitter, 1);

    connect(btnConnect, &QPushButton::clicked, this, &SimulatorWindow::onConnectAll);
    connect(btnDisconnect, &QPushButton::clicked, this, &SimulatorWindow::onDisconnectAll);
    connect(btnAdd, &QPushButton::clicked, this, &SimulatorWindow::onAddDevice);
    connect(btnRemove, &QPushButton::clicked, this, &SimulatorWindow::onRemoveDevice);
    connect(m_deviceList, &QListWidget::currentRowChanged, this,
            &SimulatorWindow::onDeviceSelectionChanged);
    connect(btnApply, &QPushButton::clicked, this, &SimulatorWindow::onApplyFaults);
    connect(m_jamButton, &QPushButton::clicked, this, &SimulatorWindow::onToggleJammed);

    // 默认创建两台柜机，便于演示多柜机管理
    onAddDevice();
    onAddDevice();
    m_deviceList->setCurrentRow(0);
}

VirtualDevice *SimulatorWindow::currentDevice() const
{
    const int row = m_deviceList->currentRow();
    if (row < 0 || row >= m_devices.size())
        return nullptr;
    return m_devices.at(row);
}

void SimulatorWindow::onAddDevice()
{
    ++m_deviceCounter;
    const QString deviceId = QStringLiteral("LOCKER-%1").arg(m_deviceCounter, 2, 10, QLatin1Char('0'));
    const QString location = QStringLiteral("9A201 门口 %1 号柜").arg(m_deviceCounter);
    const int doorCount = (m_deviceCounter % 2 == 0) ? 16 : 24;

    auto *dev = new VirtualDevice(deviceId, QStringLiteral("SL-%1A").arg(doorCount), location,
                                  doorCount, this);
    connect(dev, &VirtualDevice::logMessage, this, &SimulatorWindow::onAppendLog);
    connect(dev, &VirtualDevice::stateChanged, this, &SimulatorWindow::onDeviceStateChanged);
    connect(dev, &VirtualDevice::connectionChanged, this, &SimulatorWindow::onConnectionChanged);
    m_devices.append(dev);

    m_deviceList->addItem(deviceId);
    m_deviceList->setCurrentRow(m_devices.size() - 1);
    onAppendLog(deviceId, QStringLiteral("系统"),
                QStringLiteral("已创建虚拟柜机，共 %1 个格口").arg(doorCount));
}

void SimulatorWindow::onRemoveDevice()
{
    const int row = m_deviceList->currentRow();
    if (row < 0 || row >= m_devices.size())
        return;
    VirtualDevice *dev = m_devices.takeAt(row);
    dev->disconnectFromServer();
    dev->deleteLater();
    delete m_deviceList->takeItem(row);
    rebuildDoorGrid();
}

void SimulatorWindow::setServer(const QString &host, quint16 port)
{
    if (!host.trimmed().isEmpty())
        m_hostEdit->setText(host.trimmed());
    if (port > 0)
        m_portSpin->setValue(port);
}

void SimulatorWindow::connectAllNow()
{
    for (VirtualDevice *dev : m_devices) {
        m_log->appendPlainText(QStringLiteral("%1 [%2] 系统  发起连接 %3:%4")
                                   .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                        dev->deviceId(),
                                        m_hostEdit->text().trimmed())
                                   .arg(m_portSpin->value()));
    }
    onConnectAll();
}

void SimulatorWindow::onConnectAll()
{
    for (VirtualDevice *dev : m_devices)
        dev->connectToServer(m_hostEdit->text().trimmed(), static_cast<quint16>(m_portSpin->value()));
}

void SimulatorWindow::onDisconnectAll()
{
    for (VirtualDevice *dev : m_devices)
        dev->disconnectFromServer();
}

void SimulatorWindow::onDeviceSelectionChanged()
{
    VirtualDevice *dev = currentDevice();
    if (!dev) {
        m_deviceInfo->setText(QStringLiteral("未选择柜机"));
        rebuildDoorGrid();
        return;
    }
    m_deviceInfo->setText(QStringLiteral("%1 · %2 · %3 · %4 个格口")
                              .arg(dev->deviceId(), dev->model(), dev->location())
                              .arg(dev->doorCount()));

    m_latencySpin->setValue(dev->latencyMs());
    m_lossSpin->setValue(dev->packetLossPercent());
    m_ignoreCmdCheck->setChecked(dev->ignoreCommands());
    m_jamCombo->clear();
    for (int i = 1; i <= dev->doorCount(); ++i)
        m_jamCombo->addItem(QString::number(i));

    rebuildDoorGrid();
}

void SimulatorWindow::rebuildDoorGrid()
{
    while (QLayoutItem *item = m_gridLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
    m_doorButtons.clear();

    VirtualDevice *dev = currentDevice();
    if (!dev)
        return;

    const int columns = 6;
    const QVector<VirtualDevice::Door> doors = dev->doors();
    for (int i = 0; i < doors.size(); ++i) {
        const VirtualDevice::Door &d = doors.at(i);
        auto *btn = new QPushButton(QString::number(d.no), m_gridHost);
        btn->setProperty("doorNo", d.no);
        btn->setMinimumSize(72, 50);
        QString bg = QStringLiteral("#F8FAFE");
        QString fg = QStringLiteral("#64748B");
        QString border = QStringLiteral("#E4EBF5");
        if (d.state == QLatin1String("occupied")) {
            bg = QStringLiteral("#EFF6FF");
            fg = QStringLiteral("#1D4ED8");
            border = QStringLiteral("#BFD7F7");
        } else if (d.state == QLatin1String("fault")) {
            bg = QStringLiteral("#FEF3F1");
            fg = QStringLiteral("#C0392B");
            border = QStringLiteral("#F3BEB6");
        } else if (d.state == QLatin1String("open")) {
            bg = QStringLiteral("#FFF9EC");
            fg = QStringLiteral("#B45309");
            border = QStringLiteral("#F2CE8E");
        }
        btn->setStyleSheet(QStringLiteral(
                               "QPushButton{background:%1;color:%2;border:1px solid %3;"
                               "border-radius:10px;font-size:16px;font-weight:700;}"
                               "QPushButton:hover{border-color:#2F6FED;}")
                               .arg(bg, fg, border));
        connect(btn, &QPushButton::clicked, this, &SimulatorWindow::onDoorClicked);
        m_gridLayout->addWidget(btn, i / columns, i % columns);
        m_doorButtons.insert(d.no, btn);
    }
    m_gridLayout->setRowStretch(doors.size() / columns + 1, 1);
}

void SimulatorWindow::onDoorClicked()
{
    auto *btn = qobject_cast<QPushButton *>(sender());
    VirtualDevice *dev = currentDevice();
    if (!btn || !dev)
        return;
    dev->toggleDoorState(btn->property("doorNo").toInt());
}

void SimulatorWindow::onApplyFaults()
{
    VirtualDevice *dev = currentDevice();
    if (!dev) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一台柜机"));
        return;
    }
    dev->setLatencyMs(m_latencySpin->value());
    dev->setPacketLossPercent(m_lossSpin->value());
    dev->setIgnoreCommands(m_ignoreCmdCheck->isChecked());
    onAppendLog(dev->deviceId(), QStringLiteral("故障"),
                QStringLiteral("参数已更新：延迟 %1ms，丢包 %2%，忽略命令 %3")
                    .arg(m_latencySpin->value())
                    .arg(m_lossSpin->value())
                    .arg(m_ignoreCmdCheck->isChecked() ? QStringLiteral("是") : QStringLiteral("否")));
}

void SimulatorWindow::onToggleJammed()
{
    VirtualDevice *dev = currentDevice();
    if (!dev || m_jamCombo->currentText().isEmpty())
        return;
    const int doorNo = m_jamCombo->currentText().toInt();
    dev->setDoorJammed(doorNo, !dev->isDoorJammed(doorNo));
    onAppendLog(dev->deviceId(), QStringLiteral("故障"),
                QStringLiteral("%1 号格口卡阻状态已切换为 %2")
                    .arg(doorNo)
                    .arg(dev->isDoorJammed(doorNo) ? QStringLiteral("卡阻") : QStringLiteral("正常")));
    rebuildDoorGrid();
}

void SimulatorWindow::onAppendLog(const QString &deviceId, const QString &direction,
                                  const QString &text)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    m_log->appendPlainText(QStringLiteral("%1 [%2] %3  %4").arg(ts, deviceId, direction, text));
}

void SimulatorWindow::onDeviceStateChanged(const QString &deviceId)
{
    if (currentDevice() && currentDevice()->deviceId() == deviceId)
        rebuildDoorGrid();
}

void SimulatorWindow::onConnectionChanged(const QString &deviceId, bool connected)
{
    for (int i = 0; i < m_deviceList->count() && i < m_devices.size(); ++i) {
        if (m_devices.at(i)->deviceId() != deviceId)
            continue;
        QListWidgetItem *item = m_deviceList->item(i);
        item->setText(QStringLiteral("%1  %2").arg(deviceId,
                                                   connected ? QStringLiteral("● 已连接")
                                                             : QStringLiteral("○ 未连接")));
        break;
    }
}
