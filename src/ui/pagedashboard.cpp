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
    cards->addWidget(createStatCard(QStringLiteral("在线柜机"), QStringLiteral("已建立 TCP 通信链路"), &m_onlineValue));
    cards->addWidget(createStatCard(QStringLiteral("格口总数"), QStringLiteral("全部柜机格口合计"), &m_doorValue));
    cards->addWidget(createStatCard(QStringLiteral("已占用格口"), QStringLiteral("内有待取包裹"), &m_occupiedValue));
    cards->addWidget(createStatCard(QStringLiteral("今日开柜"), QStringLiteral("成功开柜次数"), &m_todayValue));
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
    m_deviceTable->horizontalHeader()->setStretchLastSection(true);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(DeviceModel::ColId, QHeaderView::ResizeToContents);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(DeviceModel::ColLocation, QHeaderView::Stretch);
    m_deviceTable->setShowGrid(false);
    tableCard->layout()->addWidget(m_deviceTable);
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

QFrame *DashboardPage::createStatCard(const QString &label, const QString &hint, QLabel **valueLabel)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("statCard"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 14, 16, 14);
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
    m_deviceTable->resizeColumnsToContents();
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
