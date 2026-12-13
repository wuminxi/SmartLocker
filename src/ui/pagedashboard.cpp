#include "pagedashboard.h"

#include "core/devicemodel.h"
#include "core/eventmodel.h"
#include "core/lockerservice.h"
#include "theme.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QTableView>
#include <QVBoxLayout>

DashboardPage::DashboardPage(LockerService *service, DeviceModel *deviceModel,
                             EventModel *eventModel, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_deviceModel(deviceModel)
    , m_eventModel(eventModel)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(14);

    // ---- 指标卡 ----
    auto *cards = new QHBoxLayout;
    cards->setSpacing(14);
    cards->addWidget(createStatCard(QStringLiteral("server"), theme::primary(),
                                    QStringLiteral("#EAF2FE"), QStringLiteral("在线柜机"),
                                    QStringLiteral("已建立 TCP 通信链路"), &m_onlineValue));
    cards->addWidget(createStatCard(QStringLiteral("grid-2x2"), QStringLiteral("#5B62E8"),
                                    QStringLiteral("#EDEDFD"), QStringLiteral("格口总数"),
                                    QStringLiteral("全部柜机格口合计"), &m_doorValue));
    cards->addWidget(createStatCard(QStringLiteral("package"), theme::warning(),
                                    QStringLiteral("#FEF4E4"), QStringLiteral("已占用格口"),
                                    QStringLiteral("内有待取包裹"), &m_occupiedValue));
    cards->addWidget(createStatCard(QStringLiteral("door-open"), theme::success(),
                                    QStringLiteral("#E7F7F0"), QStringLiteral("今日开柜"),
                                    QStringLiteral("成功开柜次数"), &m_todayValue));
    root->addLayout(cards);

    auto *body = new QHBoxLayout;
    body->setSpacing(14);

    // ---- 柜机总表 ----
    QFrame *tableCard = ui::card(QStringLiteral("柜机状态总览"));
    m_deviceTable = new QTableView(tableCard);
    m_deviceTable->setModel(m_deviceModel);
    m_deviceTable->setAlternatingRowColors(true);
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_deviceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deviceTable->verticalHeader()->setVisible(false);
    m_deviceTable->verticalHeader()->setDefaultSectionSize(34);
    m_deviceTable->horizontalHeader()->setStretchLastSection(false);
    m_deviceTable->setShowGrid(false);
    for (int c = 0; c < DeviceModel::ColumnCount; ++c)
        m_deviceTable->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(DeviceModel::ColLocation, QHeaderView::Stretch);
    m_deviceTable->horizontalHeader()->setMinimumSectionSize(56);
    m_deviceTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *tableLayout = qobject_cast<QVBoxLayout *>(tableCard->layout());
    tableLayout->addWidget(m_deviceTable, 1);

    // ---- 卡片底部：链路说明 + 装饰插画（填满表格下方的留白）----
    auto *banner = new QWidget(tableCard);
    auto *bannerLayout = new QHBoxLayout(banner);
    bannerLayout->setContentsMargins(4, 2, 4, 0);
    bannerLayout->setSpacing(14);
    auto *heroHint = new QLabel(
        QStringLiteral("柜机注册后自动建立格口模型：状态上报写入数据库，"
                       "开门与心跳异常由业务层判定并推送事件，界面只负责呈现。"),
        banner);
    heroHint->setObjectName(QStringLiteral("heroHint"));
    heroHint->setWordWrap(true);
    heroHint->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
    auto *heroPic = new QLabel(banner);
    heroPic->setPixmap(QPixmap(QStringLiteral(":/res/images/hero-locker.png"))
                           .scaledToHeight(196, Qt::SmoothTransformation));
    heroPic->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    bannerLayout->addWidget(heroHint, 1);
    bannerLayout->addWidget(heroPic, 0);
    tableLayout->addWidget(banner);

    body->addWidget(tableCard, 3);

    // ---- 最近事件 ----
    QFrame *eventCard = ui::card(QStringLiteral("最近事件"));
    auto *eventHead = new QHBoxLayout;
    m_alertValue = ui::pill(QStringLiteral("待确认 0"), eventCard);
    eventHead->addWidget(m_alertValue);
    eventHead->addStretch();
    eventCard->layout()->addItem(eventHead);

    m_eventList = new QListWidget(eventCard);
    m_eventList->setObjectName(QStringLiteral("eventList"));
    m_eventList->setWordWrap(true);
    eventCard->layout()->addWidget(m_eventList);
    body->addWidget(eventCard, 2);

    root->addLayout(body, 1);

    connect(m_service, &LockerService::devicesChanged, this, &DashboardPage::refreshAll);
    connect(m_service, &LockerService::doorsChanged, this, [this](const QString &) { refreshAll(); });
    connect(m_service, &LockerService::eventRaised, this, &DashboardPage::appendEvent);

    refreshAll();
}

QFrame *DashboardPage::createStatCard(const QString &iconName, const QString &iconColor,
                                      const QString &tint, const QString &label, const QString &hint,
                                      QLabel **valueLabel)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("statCard"));
    auto *outer = new QHBoxLayout(frame);
    outer->setContentsMargins(16, 16, 16, 16);
    outer->setSpacing(12);
    outer->addWidget(ui::badge(iconName, iconColor, tint, frame), 0, Qt::AlignTop);

    auto *layout = new QVBoxLayout;
    layout->setSpacing(2);
    auto *value = new QLabel(QStringLiteral("0"), frame);
    value->setObjectName(QStringLiteral("statValue"));
    auto *name = new QLabel(label, frame);
    name->setObjectName(QStringLiteral("statLabel"));
    auto *tip = new QLabel(hint, frame);
    tip->setObjectName(QStringLiteral("statHint"));

    layout->addWidget(value);
    layout->addWidget(name);
    layout->addWidget(tip);
    outer->addLayout(layout, 1);
    *valueLabel = value;
    return frame;
}

void DashboardPage::refreshAll()
{
    const int online = m_service->onlineDeviceCount();
    const int totalDevices = m_service->devices().size();
    m_onlineValue->setText(QStringLiteral("%1 / %2").arg(online).arg(totalDevices));
    m_doorValue->setText(QString::number(m_service->totalDoorCount()));
    m_occupiedValue->setText(QString::number(m_service->occupiedDoorCount()));

    // 今日开柜次数按柜机维度汇总（由数据库按当日事件统计）
    int opened = 0;
    for (const DeviceRecord &d : m_service->devices())
        opened += d.openedToday;
    m_todayValue->setText(QStringLiteral("%1 次").arg(opened));

    m_alertValue->setText(QStringLiteral("待确认 %1").arg(m_eventModel->unackedCount()));
}

void DashboardPage::appendEvent(const EventRecord &event)
{
    QString color = QStringLiteral("#5A6B80");
    if (event.level == QLatin1String("critical"))
        color = QStringLiteral("#C0392B");
    else if (event.level == QLatin1String("warning"))
        color = QStringLiteral("#B9770B");

    const QString time = event.ts.right(8);
    auto *item = new QListWidgetItem(QStringLiteral("%1  %2").arg(time, event.message));
    item->setForeground(QColor(color));
    m_eventList->insertItem(0, item);
    while (m_eventList->count() > 120)
        delete m_eventList->takeItem(m_eventList->count() - 1);

    m_alertValue->setText(QStringLiteral("待确认 %1").arg(m_eventModel->unackedCount()));
}
