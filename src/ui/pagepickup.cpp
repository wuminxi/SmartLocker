#include "pagepickup.h"

#include "core/commandmodel.h"
#include "core/lockerservice.h"
#include "theme.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>

PickupPage::PickupPage(LockerService *service, CommandModel *commandModel, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_commandModel(commandModel)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(14);

    // ---- 左：取件操作 ----
    auto *left = new QVBoxLayout;
    left->setSpacing(12);

    QFrame *pickCard = ui::card(QStringLiteral("取件码校验与开柜"));
    auto *pickLayout = new QVBoxLayout;
    pickLayout->setSpacing(10);

    auto *tip = new QLabel(QStringLiteral("请输入 6 位取件码，系统校验通过后向柜机下发开柜命令，"
                                          "并等待设备返回执行结果。"),
                           pickCard);
    tip->setObjectName(QStringLiteral("pageSub"));
    tip->setWordWrap(true);
    pickLayout->addWidget(tip);

    m_codeInput = new QLineEdit(pickCard);
    m_codeInput->setObjectName(QStringLiteral("codeInput"));
    m_codeInput->setPlaceholderText(QStringLiteral("例如 7K3M9P"));
    m_codeInput->setMaxLength(12);
    pickLayout->addWidget(m_codeInput);

    auto *btnRow = new QHBoxLayout;
    m_btnVerify = new QPushButton(QStringLiteral("校验取件码"), pickCard);
    m_btnOpen = new QPushButton(QStringLiteral("开柜取件"), pickCard);
    m_btnOpen->setObjectName(QStringLiteral("primary"));
    m_btnOpen->setEnabled(false);
    btnRow->addWidget(m_btnVerify);
    btnRow->addWidget(m_btnOpen);
    pickLayout->addLayout(btnRow);

    auto *resultBox = new QFrame(pickCard);
    resultBox->setStyleSheet(QStringLiteral(
        "QFrame{background:#F7F9FC;border:1px solid #E3E8EF;border-radius:8px;}"));
    auto *resultLayout = new QVBoxLayout(resultBox);
    resultLayout->setContentsMargins(14, 12, 14, 12);
    resultLayout->setSpacing(4);
    m_resultTitle = new QLabel(QStringLiteral("等待输入取件码"), resultBox);
    m_resultTitle->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:#25313F;border:none;"));
    m_resultDetail = new QLabel(QStringLiteral("校验通过后可点击「开柜取件」"), resultBox);
    m_resultDetail->setStyleSheet(QStringLiteral("font-size:12px;color:#8A96A8;border:none;"));
    m_resultDetail->setWordWrap(true);
    resultLayout->addWidget(m_resultTitle);
    resultLayout->addWidget(m_resultDetail);
    pickLayout->addWidget(resultBox);

    m_stepLabel = new QLabel(pickCard);
    m_stepLabel->setObjectName(QStringLiteral("pageSub"));
    m_stepLabel->setWordWrap(true);
    pickLayout->addWidget(m_stepLabel);

    pickCard->layout()->addItem(pickLayout);
    left->addWidget(pickCard);

    // ---- 左上：待取件包裹（双击一行即填入取件码） ----
    QFrame *parcelCard = ui::card(QStringLiteral("待取件包裹"));
    m_parcelModel = new QStandardItemModel(0, 4, this);
    m_parcelModel->setHorizontalHeaderLabels({QStringLiteral("柜机"), QStringLiteral("格口"),
                                              QStringLiteral("取件码"), QStringLiteral("存放时间")});
    m_parcelTable = new QTableView(parcelCard);
    m_parcelTable->setModel(m_parcelModel);
    m_parcelTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_parcelTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_parcelTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_parcelTable->verticalHeader()->setVisible(false);
    m_parcelTable->verticalHeader()->setDefaultSectionSize(30);
    m_parcelTable->horizontalHeader()->setStretchLastSection(true);
    m_parcelTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_parcelTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_parcelTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_parcelTable->setShowGrid(false);
    m_parcelTable->setAlternatingRowColors(true);
    m_parcelTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    parcelCard->layout()->addWidget(m_parcelTable);
    left->addWidget(parcelCard, 1);

    auto *leftHost = new QWidget(this);
    leftHost->setLayout(left);
    left->setContentsMargins(0, 0, 0, 0);
    root->addWidget(leftHost, 4);

    // ---- 右：命令记录 ----
    QFrame *cmdCard = ui::card(QStringLiteral("命令下发记录"));
    m_commandTable = new QTableView(cmdCard);
    m_commandTable->setModel(m_commandModel);
    m_commandTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_commandTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_commandTable->verticalHeader()->setVisible(false);
    m_commandTable->verticalHeader()->setDefaultSectionSize(30);
    m_commandTable->horizontalHeader()->setStretchLastSection(false);
    for (int c = 0; c < CommandModel::ColumnCount; ++c)
        m_commandTable->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_commandTable->horizontalHeader()->setSectionResizeMode(CommandModel::ColStatus,
                                                             QHeaderView::Stretch);
    m_commandTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_commandTable->setShowGrid(false);
    m_commandTable->setAlternatingRowColors(true);
    cmdCard->layout()->addWidget(m_commandTable);
    root->addWidget(cmdCard, 5);

    connect(m_btnVerify, &QPushButton::clicked, this, &PickupPage::onVerify);
    connect(m_btnOpen, &QPushButton::clicked, this, &PickupPage::onOpen);
    connect(m_codeInput, &QLineEdit::returnPressed, this, &PickupPage::onVerify);
    connect(m_codeInput, &QLineEdit::textChanged, this, [this](const QString &) { resetResult(); });
    connect(m_service, &LockerService::commandUpdated, this, &PickupPage::onCommandUpdated);
    connect(m_service, &LockerService::doorsChanged, this, [this](const QString &) { refreshParcels(); });
    connect(m_service, &LockerService::devicesChanged, this, [this]() { refreshParcels(); });
    connect(m_parcelTable, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        const QModelIndex codeIndex = m_parcelModel->index(index.row(), 2);
        m_codeInput->setText(codeIndex.data().toString());
        onVerify();
    });
    refreshParcels();

    connect(m_service, &LockerService::doorsChanged, this, [this](const QString &deviceId) {
        if (deviceId == m_verifiedDevice && m_verifiedDoor > 0) {
            for (const DoorRecord &d : m_service->doors(deviceId)) {
                if (d.doorNo == m_verifiedDoor && d.state != QLatin1String(proto::door::Occupied)) {
                    setResult(QStringLiteral("取件完成"),
                              QStringLiteral("格口 %1-%2 已关闭，包裹取出成功。")
                                  .arg(deviceId).arg(m_verifiedDoor),
                              QStringLiteral("ok"));
                    m_verifiedDoor = 0;
                    m_btnOpen->setEnabled(false);
                    break;
                }
            }
        }
    });
}

void PickupPage::refreshParcels()
{
    if (!m_parcelModel)
        return;
    m_parcelModel->removeRows(0, m_parcelModel->rowCount());
    int row = 0;
    for (const DeviceRecord &dev : m_service->devices()) {
        for (const DoorRecord &d : m_service->doors(dev.deviceId)) {
            if (d.state != QLatin1String(proto::door::Occupied))
                continue;
            m_parcelModel->insertRow(row);
            m_parcelModel->setItem(row, 0, new QStandardItem(dev.deviceId));
            m_parcelModel->setItem(row, 1,
                                   new QStandardItem(QStringLiteral("%1 号").arg(d.doorNo)));
            auto *codeItem = new QStandardItem(d.parcelCode.isEmpty() ? QStringLiteral("—")
                                                                    : d.parcelCode);
            codeItem->setForeground(QColor(0x1D, 0x4E, 0xD8));
            m_parcelModel->setItem(row, 2, codeItem);
            m_parcelModel->setItem(row, 3, new QStandardItem(d.updatedAt));
            ++row;
        }
    }
}

void PickupPage::pickupCode(const QString &code)
{
    m_codeInput->setText(code);
    onVerify();
    onOpen();
}

void PickupPage::resetResult()
{
    m_verifiedDevice.clear();
    m_verifiedDoor = 0;
    m_btnOpen->setEnabled(false);
    m_resultTitle->setText(QStringLiteral("等待输入取件码"));
    m_resultDetail->setText(QStringLiteral("校验通过后可点击「开柜取件」"));
    m_resultDetail->setStyleSheet(QStringLiteral("font-size:12px;color:#8A96A8;border:none;"));
    m_stepLabel->clear();
}

void PickupPage::setResult(const QString &title, const QString &detail, const QString &level)
{
    m_resultTitle->setText(title);
    m_resultDetail->setText(detail);
    QString color = QStringLiteral("#25313F");
    if (level == QLatin1String("ok"))
        color = QStringLiteral("#189A5B");
    else if (level == QLatin1String("error"))
        color = QStringLiteral("#C0392B");
    else if (level == QLatin1String("warning"))
        color = QStringLiteral("#B9770B");
    m_resultTitle->setStyleSheet(
        QStringLiteral("font-size:15px;font-weight:700;color:%1;border:none;").arg(color));
    m_resultDetail->setStyleSheet(
        QStringLiteral("font-size:12px;color:#5A6B80;border:none;"));
}

void PickupPage::onVerify()
{
    QString deviceId;
    int doorNo = 0;
    QString error;
    if (!m_service->verifyPickupCode(m_codeInput->text(), &deviceId, &doorNo, &error)) {
        setResult(QStringLiteral("校验未通过"), error, QStringLiteral("error"));
        m_verifiedDevice.clear();
        m_verifiedDoor = 0;
        m_btnOpen->setEnabled(false);
        return;
    }

    m_verifiedDevice = deviceId;
    m_verifiedDoor = doorNo;
    m_lastDoorNo = doorNo;
    const DeviceRecord dev = m_service->deviceById(deviceId);
    setResult(QStringLiteral("校验通过"),
              QStringLiteral("包裹位于柜机 %1（%2），%3 号格口。柜机当前在线，可下发开柜命令。")
                  .arg(deviceId, dev.location).arg(doorNo),
              QStringLiteral("ok"));
    m_stepLabel->setText(QStringLiteral("流程：校验取件码 → 生成命令序号并下发 → 等待设备应答 → "
                                        "柜门开启 → 收件人取件 → 柜门关闭 → 格口置为空闲"));
    m_btnOpen->setEnabled(true);
}

void PickupPage::onOpen()
{
    const QString code = m_codeInput->text().trimmed().toUpper();
    QString error;
    if (!m_service->openDoorByCode(code, &error)) {
        setResult(QStringLiteral("开柜失败"), error, QStringLiteral("error"));
        return;
    }
    setResult(QStringLiteral("命令已下发"),
              QStringLiteral("已向柜机 %1 的 %2 号格口下发开柜命令，等待应答（超时 %3 秒后自动重试）。")
                  .arg(m_verifiedDevice).arg(m_verifiedDoor).arg(3),
              QStringLiteral("warning"));
    m_btnOpen->setEnabled(false);
    emit toastRequested(QStringLiteral("开柜命令已下发，等待柜机应答"), QStringLiteral("info"));
}

void PickupPage::onCommandUpdated(qint64 commandId, const QString &status)
{
    Q_UNUSED(commandId)
    if (status == QLatin1String("ok")) {
        setResult(QStringLiteral("开柜成功"),
                  QStringLiteral("柜机应答成功，%1 号格口柜门已打开，请取走包裹后关闭柜门。")
                      .arg(m_lastDoorNo),
                  QStringLiteral("ok"));
    } else if (status == QLatin1String("retry")) {
        setResult(QStringLiteral("等待应答中"),
                  QStringLiteral("柜机未在 3 秒内应答，已自动重发命令。"),
                  QStringLiteral("warning"));
    } else if (status == QLatin1String("timeout")) {
        setResult(QStringLiteral("命令超时"),
                  QStringLiteral("重试后仍未收到柜机应答，已生成告警记录，请检查柜机网络或串口状态。"),
                  QStringLiteral("error"));
    } else if (status == QLatin1String("failed")) {
        setResult(QStringLiteral("开柜失败"),
                  QStringLiteral("柜机返回执行失败，详情见事件告警页。"),
                  QStringLiteral("error"));
    }
}
