#include "pagelockers.h"

#include "core/devicemodel.h"
#include "core/lockermodel.h"
#include "core/lockerservice.h"
#include "theme.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QTableView>
#include <QVBoxLayout>

namespace {
constexpr int kGridColumns = 6;

QString doorButtonStyle(const QString &state)
{
    QString bg = QStringLiteral("#F8FAFE");
    QString border = QStringLiteral("#E4EBF5");
    QString color = QStringLiteral("#64748B");
    if (state == QLatin1String(proto::door::Occupied)) {
        bg = QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, "
                            "stop:0 #EFF6FF, stop:1 #DEEBFF)");
        border = QStringLiteral("#BFD7F7");
        color = QStringLiteral("#1D4ED8");
    } else if (state == QLatin1String(proto::door::Open)) {
        bg = QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, "
                            "stop:0 #FFF9EC, stop:1 #FEEDD2)");
        border = QStringLiteral("#F2CE8E");
        color = QStringLiteral("#B45309");
    } else if (state == QLatin1String(proto::door::Fault)) {
        bg = QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, "
                            "stop:0 #FEF3F1, stop:1 #FCE4E1)");
        border = QStringLiteral("#F3BEB6");
        color = QStringLiteral("#C0392B");
    }
    return QStringLiteral(
               "QPushButton{background:%1;border:1px solid %2;border-radius:10px;color:%3;"
               "font-size:17px;font-weight:700;min-width:78px;min-height:50px;}"
               "QPushButton:hover{border-color:#2F6FED;}"
               "QPushButton:pressed{background:#EAF2FE;}")
        .arg(bg, border, color);
}
}

LockersPage::LockersPage(LockerService *service, DeviceModel *deviceModel, LockerModel *lockerModel,
                         QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_deviceModel(deviceModel)
    , m_lockerModel(lockerModel)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    // ---- 左：柜机列表 ----
    QFrame *leftCard = ui::card(QStringLiteral("柜机列表"));
    m_deviceTable = new QTableView(leftCard);
    m_deviceTable->setModel(m_deviceModel);
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_deviceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deviceTable->verticalHeader()->setVisible(false);
    m_deviceTable->verticalHeader()->setDefaultSectionSize(36);
    m_deviceTable->setShowGrid(false);
    m_deviceTable->setAlternatingRowColors(true);
    m_deviceTable->horizontalHeader()->setStretchLastSection(false);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(DeviceModel::ColId, QHeaderView::ResizeToContents);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(DeviceModel::ColLocation, QHeaderView::Stretch);
    // 左侧栏较窄，只展示柜机编号与安装位置，其余列供总览页使用
    for (int c = DeviceModel::ColModel; c < DeviceModel::ColumnCount; ++c)
        m_deviceTable->setColumnHidden(c, true);
    m_deviceTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftCard->layout()->addWidget(m_deviceTable);
    leftCard->setMinimumWidth(300);
    splitter->addWidget(leftCard);

    // ---- 右：信息 + 格口网格 + 明细 ----
    auto *right = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(12);

    QFrame *infoCard = new QFrame(right);
    infoCard->setObjectName(QStringLiteral("card"));
    auto *infoLayout = new QHBoxLayout(infoCard);
    infoLayout->setContentsMargins(16, 12, 16, 12);

    auto *infoText = new QVBoxLayout;
    m_infoTitle = new QLabel(QStringLiteral("未选择柜机"), infoCard);
    m_infoTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_infoSub = new QLabel(QStringLiteral("请从左侧选择一台柜机"), infoCard);
    m_infoSub->setObjectName(QStringLiteral("pageSub"));
    infoText->addWidget(m_infoTitle);
    infoText->addWidget(m_infoSub);
    infoLayout->addLayout(infoText);
    infoLayout->addStretch();

    m_pillOnline = ui::pill(QStringLiteral("离线"), infoCard);
    m_pillIdle = ui::pill(QStringLiteral("空闲 0"), infoCard);
    m_pillOccupied = ui::pill(QStringLiteral("占用 0"), infoCard);
    m_pillFault = ui::pill(QStringLiteral("故障 0"), infoCard);
    infoLayout->addWidget(m_pillOnline);
    infoLayout->addWidget(m_pillIdle);
    infoLayout->addWidget(m_pillOccupied);
    infoLayout->addWidget(m_pillFault);
    rightLayout->addWidget(infoCard);

    QFrame *gridCard = ui::card(QStringLiteral("格口状态"));
    auto *gridToolbar = new QHBoxLayout;
    m_selectionLabel = new QLabel(QStringLiteral("未选择格口"), gridCard);
    m_selectionLabel->setObjectName(QStringLiteral("pageSub"));
    gridToolbar->addWidget(m_selectionLabel);
    gridToolbar->addStretch();

    m_btnStore = new QPushButton(QStringLiteral("存件登记"), gridCard);
    m_btnOpen = new QPushButton(QStringLiteral("开柜"), gridCard);
    m_btnOpen->setObjectName(QStringLiteral("primary"));
    m_btnRelease = new QPushButton(QStringLiteral("释放格口"), gridCard);
    m_btnRelease->setObjectName(QStringLiteral("danger"));
    m_btnSync = new QPushButton(QStringLiteral("同步状态"), gridCard);
    gridToolbar->addWidget(m_btnStore);
    gridToolbar->addWidget(m_btnOpen);
    gridToolbar->addWidget(m_btnRelease);
    gridToolbar->addWidget(m_btnSync);
    gridCard->layout()->addItem(gridToolbar);

    auto *scroll = new QScrollArea(gridCard);
    scroll->setWidgetResizable(true);
    m_gridHost = new QWidget(scroll);
    m_gridLayout = new QGridLayout(m_gridHost);
    m_gridLayout->setContentsMargins(4, 4, 4, 4);
    m_gridLayout->setSpacing(8);
    m_gridLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    scroll->setWidget(m_gridHost);
    gridCard->layout()->addWidget(scroll);
    rightLayout->addWidget(gridCard, 3);

    QFrame *detailCard = ui::card(QStringLiteral("格口明细"));
    m_doorTable = new QTableView(detailCard);
    m_doorTable->setModel(m_lockerModel);
    m_doorTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_doorTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_doorTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_doorTable->verticalHeader()->setVisible(false);
    m_doorTable->verticalHeader()->setDefaultSectionSize(30);
    m_doorTable->horizontalHeader()->setStretchLastSection(true);
    m_doorTable->setShowGrid(false);
    m_doorTable->setAlternatingRowColors(true);
    detailCard->layout()->addWidget(m_doorTable);
    rightLayout->addWidget(detailCard, 2);

    splitter->addWidget(right);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 8);
    splitter->setSizes({330, 1050});
    root->addWidget(splitter);

    connect(m_deviceTable->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &LockersPage::onDeviceSelectionChanged);
    connect(m_doorTable, &QTableView::clicked, this, &LockersPage::onLockerRowClicked);
    connect(m_btnStore, &QPushButton::clicked, this, &LockersPage::onStoreParcel);
    connect(m_btnOpen, &QPushButton::clicked, this, &LockersPage::onOpenDoor);
    connect(m_btnRelease, &QPushButton::clicked, this, &LockersPage::onReleaseDoor);
    connect(m_btnSync, &QPushButton::clicked, this, &LockersPage::onSyncStatus);
    connect(m_service, &LockerService::doorsChanged, this, &LockersPage::onDoorsChanged);

    refreshDeviceList();
}

void LockersPage::refreshDeviceList()
{
    const QString keep = m_currentDevice;
    if (m_deviceModel->rowCount() == 0) {
        m_currentDevice.clear();
        m_gridKey.clear();
        updateInfoBar();
        return;
    }

    int row = 0;
    for (int i = 0; i < m_deviceModel->rowCount(); ++i) {
        if (m_deviceModel->deviceAt(i).deviceId == keep) {
            row = i;
            break;
        }
    }
    m_deviceTable->selectRow(row);
    onDeviceSelectionChanged();
}

void LockersPage::onDeviceSelectionChanged()
{
    const QModelIndexList rows = m_deviceTable->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const QString deviceId = m_deviceModel->deviceAt(rows.first().row()).deviceId;
    if (deviceId == m_currentDevice) {
        refreshSelectedDevice();
        return;
    }
    m_currentDevice = deviceId;
    m_currentDoor = 0;
    refreshSelectedDevice();
}

// 格口数量或状态变化（如注册后补齐格口模型）后，保证网格与明细表同步刷新
void LockersPage::onDoorsChanged(const QString &deviceId)
{
    if (!deviceId.isEmpty() && deviceId != m_currentDevice)
        return;
    if (m_currentDevice.isEmpty())
        return;
    refreshSelectedDevice();
}

void LockersPage::refreshSelectedDevice()
{
    if (m_currentDevice.isEmpty())
        return;
    const QVector<DoorRecord> doors = m_service->doors(m_currentDevice);
    m_lockerModel->setDoors(doors);
    rebuildDoorGrid(m_currentDevice);
    updateInfoBar();
}

void LockersPage::rebuildDoorGrid(const QString &deviceId)
{
    const QVector<DoorRecord> doors = m_service->doors(deviceId);
    const QString key = QStringLiteral("%1#%2").arg(deviceId).arg(doors.size());
    if (key != m_gridKey) {
        // 格口数量变化时才重建按钮，避免每次刷新闪烁
        m_doorButtons.clear();
        while (QLayoutItem *item = m_gridLayout->takeAt(0)) {
            if (QWidget *w = item->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete item;
        }
        for (int i = 0; i < doors.size(); ++i) {
            const int no = doors.at(i).doorNo;
            auto *btn = new QPushButton(QString::number(no), m_gridHost);
            btn->setProperty("doorNo", no);
            btn->setCursor(Qt::PointingHandCursor);
            connect(btn, &QPushButton::clicked, this, &LockersPage::onDoorButtonClicked);
            m_gridLayout->addWidget(btn, i / kGridColumns, i % kGridColumns);
            m_doorButtons.insert(no, btn);
        }
        m_gridKey = key;
    }
    updateDoorButtons();
}

void LockersPage::updateDoorButtons()
{
    const QVector<DoorRecord> doors = m_service->doors(m_currentDevice);
    for (const DoorRecord &d : doors) {
        QPushButton *btn = m_doorButtons.value(d.doorNo);
        if (!btn)
            continue;
        btn->setStyleSheet(doorButtonStyle(d.state));
        const QString tip = QStringLiteral("%1 号格口 · %2%3")
                                .arg(d.doorNo)
                                .arg(proto::doorStateText(d.state),
                                     d.parcelCode.isEmpty()
                                         ? QString()
                                         : QStringLiteral(" · 取件码 ") + d.parcelCode);
        btn->setToolTip(tip);
        if (d.doorNo == m_currentDoor)
            btn->setDown(true);
    }

    if (m_currentDoor > 0) {
        for (const DoorRecord &d : doors) {
            if (d.doorNo == m_currentDoor) {
                m_selectionLabel->setText(
                    QStringLiteral("已选：%1 号格口 · %2%3")
                        .arg(d.doorNo)
                        .arg(proto::doorStateText(d.state),
                             d.parcelCode.isEmpty() ? QString()
                                                    : QStringLiteral(" · 取件码 ") + d.parcelCode));
                break;
            }
        }
    } else {
        m_selectionLabel->setText(QStringLiteral("未选择格口"));
    }
}

void LockersPage::updateInfoBar()
{
    const DeviceRecord dev = m_service->deviceById(m_currentDevice);
    if (dev.deviceId.isEmpty()) {
        m_infoTitle->setText(QStringLiteral("未选择柜机"));
        m_infoSub->setText(QStringLiteral("请从左侧选择一台柜机"));
        return;
    }
    m_infoTitle->setText(QStringLiteral("%1 · %2").arg(dev.deviceId, dev.model));
    m_infoSub->setText(QStringLiteral("安装位置：%1 · 最后通信：%2")
                           .arg(dev.location,
                                dev.lastSeen.isEmpty() ? QStringLiteral("—") : dev.lastSeen));
    m_pillOnline->setText(dev.online ? QStringLiteral("在线") : QStringLiteral("离线"));
    m_pillOnline->setStyleSheet(dev.online
                                    ? QStringLiteral("background:#E6F6EC;color:#189A5B;border-radius:10px;padding:3px 10px;font-size:11px;")
                                    : QStringLiteral("background:#FDECEA;color:#C0392B;border-radius:10px;padding:3px 10px;font-size:11px;"));

    int idle = 0, occupied = 0, fault = 0, open = 0;
    for (const DoorRecord &d : m_service->doors(m_currentDevice)) {
        if (d.state == QLatin1String(proto::door::Idle))
            ++idle;
        else if (d.state == QLatin1String(proto::door::Occupied))
            ++occupied;
        else if (d.state == QLatin1String(proto::door::Fault))
            ++fault;
        else if (d.state == QLatin1String(proto::door::Open))
            ++open;
    }
    m_pillIdle->setText(QStringLiteral("空闲 %1").arg(idle));
    m_pillOccupied->setText(QStringLiteral("占用 %1").arg(occupied));
    m_pillFault->setText(open > 0 ? QStringLiteral("故障 %1 · 开启 %2").arg(fault).arg(open)
                                  : QStringLiteral("故障 %1").arg(fault));
}

int LockersPage::selectedDoorNo() const
{
    return m_currentDoor;
}

void LockersPage::onDoorButtonClicked()
{
    auto *btn = qobject_cast<QPushButton *>(sender());
    if (!btn)
        return;
    m_currentDoor = btn->property("doorNo").toInt();
    if (!m_lockerModel->doors().isEmpty()) {
        for (int i = 0; i < m_lockerModel->rowCount(); ++i) {
            if (m_lockerModel->doorAt(i).doorNo == m_currentDoor) {
                m_doorTable->selectRow(i);
                m_doorTable->scrollTo(m_lockerModel->index(i, 0));
                break;
            }
        }
    }
    updateDoorButtons();
}

void LockersPage::onLockerRowClicked(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    m_currentDoor = m_lockerModel->doorAt(index.row()).doorNo;
    updateDoorButtons();
}

void LockersPage::onStoreParcel()
{
    if (m_currentDevice.isEmpty() || m_currentDoor <= 0) {
        emit toastRequested(QStringLiteral("请先选择柜机与格口"), QStringLiteral("warning"));
        return;
    }
    bool ok = false;
    const QString note = QInputDialog::getText(this, QStringLiteral("存件登记"),
                                               QStringLiteral("包裹备注（如：顺丰 SF1234567，可留空）"),
                                               QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;

    QString code;
    QString error;
    if (!m_service->storeParcel(m_currentDevice, m_currentDoor, note, &code, &error)) {
        emit toastRequested(error, QStringLiteral("critical"));
        return;
    }
    QMessageBox::information(this, QStringLiteral("存件成功"),
                             QStringLiteral("格口 %1-%2 已存入包裹。\n取件码：%3\n\n请将取件码告知收件人。")
                                 .arg(m_currentDevice)
                                 .arg(m_currentDoor)
                                 .arg(code));
    emit toastRequested(QStringLiteral("存件成功，取件码 %1").arg(code), QStringLiteral("info"));
}

void LockersPage::onOpenDoor()
{
    if (m_currentDevice.isEmpty() || m_currentDoor <= 0) {
        emit toastRequested(QStringLiteral("请先选择柜机与格口"), QStringLiteral("warning"));
        return;
    }
    QString error;
    if (!m_service->openDoorDirect(m_currentDevice, m_currentDoor, &error)) {
        emit toastRequested(error, QStringLiteral("critical"));
        return;
    }
    emit toastRequested(QStringLiteral("已下发开柜命令：%1-%2").arg(m_currentDevice).arg(m_currentDoor),
                        QStringLiteral("info"));
}

void LockersPage::onReleaseDoor()
{
    if (m_currentDevice.isEmpty() || m_currentDoor <= 0) {
        emit toastRequested(QStringLiteral("请先选择柜机与格口"), QStringLiteral("warning"));
        return;
    }
    const auto ret = QMessageBox::question(
        this, QStringLiteral("释放格口"),
        QStringLiteral("确认将 %1-%2 强制置为空闲并清除取件码？").arg(m_currentDevice).arg(m_currentDoor),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    QString error;
    if (!m_service->releaseDoor(m_currentDevice, m_currentDoor, &error)) {
        emit toastRequested(error, QStringLiteral("critical"));
        return;
    }
    emit toastRequested(QStringLiteral("格口已释放"), QStringLiteral("info"));
}

void LockersPage::onSyncStatus()
{
    if (m_currentDevice.isEmpty()) {
        emit toastRequested(QStringLiteral("请先选择柜机"), QStringLiteral("warning"));
        return;
    }
    m_service->requestSync(m_currentDevice);
    emit toastRequested(QStringLiteral("已请求柜机同步全量格口状态"), QStringLiteral("info"));
}
