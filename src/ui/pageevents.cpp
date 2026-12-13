#include "pageevents.h"

#include "core/devicemodel.h"
#include "core/eventmodel.h"
#include "core/lockerservice.h"
#include "theme.h"

#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableView>
#include <QTextStream>
#include <QVBoxLayout>

EventsPage::EventsPage(LockerService *service, Database *db, EventModel *eventModel,
                       DeviceModel *deviceModel, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_db(db)
    , m_eventModel(eventModel)
    , m_deviceModel(deviceModel)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    QFrame *toolbar = ui::card();
    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);

    bar->addWidget(new QLabel(QStringLiteral("等级"), toolbar));
    m_levelFilter = new QComboBox(toolbar);
    m_levelFilter->addItem(QStringLiteral("全部"), QStringLiteral("all"));
    m_levelFilter->addItem(QStringLiteral("提示"), QStringLiteral("info"));
    m_levelFilter->addItem(QStringLiteral("警告"), QStringLiteral("warning"));
    m_levelFilter->addItem(QStringLiteral("严重"), QStringLiteral("critical"));
    bar->addWidget(m_levelFilter);

    bar->addSpacing(8);
    bar->addWidget(new QLabel(QStringLiteral("柜机"), toolbar));
    m_deviceFilter = new QComboBox(toolbar);
    m_deviceFilter->addItem(QStringLiteral("全部"), QStringLiteral("all"));
    for (const QString &id : m_deviceModel->deviceIds())
        m_deviceFilter->addItem(id, id);
    bar->addWidget(m_deviceFilter);
    bar->addStretch();

    m_summaryLabel = new QLabel(toolbar);
    m_summaryLabel->setObjectName(QStringLiteral("pageSub"));
    bar->addWidget(m_summaryLabel);

    auto *btnAck = new QPushButton(QStringLiteral("确认选中告警"), toolbar);
    btnAck->setObjectName(QStringLiteral("primary"));
    auto *btnExport = new QPushButton(QStringLiteral("导出 CSV"), toolbar);
    auto *btnRefresh = new QPushButton(QStringLiteral("刷新"), toolbar);
    bar->addWidget(btnRefresh);
    bar->addWidget(btnExport);
    bar->addWidget(btnAck);
    toolbar->layout()->addItem(bar);
    root->addWidget(toolbar);

    QFrame *tableCard = ui::card(QStringLiteral("事件与告警记录"));
    m_table = new QTableView(tableCard);
    m_table->setModel(m_eventModel);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(32);
    m_table->horizontalHeader()->setStretchLastSection(false);
    for (int c = 0; c < EventModel::ColumnCount; ++c)
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(EventModel::ColMessage, QHeaderView::Stretch);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    tableCard->layout()->addWidget(m_table);
    root->addWidget(tableCard, 1);

    connect(btnAck, &QPushButton::clicked, this, &EventsPage::onAcknowledge);
    connect(btnExport, &QPushButton::clicked, this, &EventsPage::onExportCsv);
    connect(btnRefresh, &QPushButton::clicked, this, &EventsPage::reload);
    connect(m_levelFilter, &QComboBox::currentIndexChanged, this, &EventsPage::onFilterChanged);
    connect(m_deviceFilter, &QComboBox::currentIndexChanged, this, &EventsPage::onFilterChanged);
    connect(m_service, &LockerService::eventRaised, this, &EventsPage::onEventRaised);
    connect(m_deviceModel, &QAbstractItemModel::modelReset, this, &EventsPage::refreshDeviceFilter);

    reload();
}

void EventsPage::refreshDeviceFilter()
{
    const QString keep = m_deviceFilter->currentData().toString();
    QSignalBlocker blocker(m_deviceFilter);
    m_deviceFilter->clear();
    m_deviceFilter->addItem(QStringLiteral("全部"), QStringLiteral("all"));
    for (const QString &id : m_deviceModel->deviceIds())
        m_deviceFilter->addItem(id, id);
    const int idx = m_deviceFilter->findData(keep);
    m_deviceFilter->setCurrentIndex(idx >= 0 ? idx : 0);
}

void EventsPage::reload()
{
    const QString level = m_levelFilter->currentData().toString();
    const QString device = m_deviceFilter->currentData().toString();
    m_eventModel->setEvents(m_db->loadEvents(300, level, device));
    m_summaryLabel->setText(QStringLiteral("共 %1 条 · 待确认 %2 条")
                                .arg(m_eventModel->rowCount())
                                .arg(m_eventModel->unackedCount()));
}

void EventsPage::onEventRaised(const EventRecord &event)
{
    if (m_levelFilter->currentData().toString() != QStringLiteral("all")
        && m_levelFilter->currentData().toString() != event.level) {
        return;
    }
    if (m_deviceFilter->currentData().toString() != QStringLiteral("all")
        && m_deviceFilter->currentData().toString() != event.deviceId) {
        return;
    }
    m_eventModel->appendEvent(event);
    m_summaryLabel->setText(QStringLiteral("共 %1 条 · 待确认 %2 条")
                                .arg(m_eventModel->rowCount())
                                .arg(m_eventModel->unackedCount()));
}

void EventsPage::onFilterChanged()
{
    reload();
}

void EventsPage::onAcknowledge()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        emit toastRequested(QStringLiteral("请先选择要确认的事件"), QStringLiteral("warning"));
        return;
    }
    int count = 0;
    for (const QModelIndex &idx : rows) {
        const EventRecord e = m_eventModel->eventAt(idx.row());
        if (e.id <= 0 || e.acked)
            continue;
        if (m_db->ackEvent(e.id)) {
            m_eventModel->markAcked(e.id);
            ++count;
        }
    }
    m_summaryLabel->setText(QStringLiteral("共 %1 条 · 待确认 %2 条")
                                .arg(m_eventModel->rowCount())
                                .arg(m_eventModel->unackedCount()));
    emit toastRequested(QStringLiteral("已确认 %1 条事件").arg(count), QStringLiteral("info"));
}

void EventsPage::onExportCsv()
{
    const QString defaultName = QStringLiteral("events_%1.csv")
                                    .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出事件记录"), defaultName, QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit toastRequested(QStringLiteral("导出失败：无法写入文件"), QStringLiteral("critical"));
        return;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "\xEF\xBB\xBF"; // 带 BOM，Excel 打开不乱码
    out << "时间,等级,柜机,格口,事件类型,描述,确认状态\n";
    for (int i = 0; i < m_eventModel->rowCount(); ++i) {
        const EventRecord e = m_eventModel->eventAt(i);
        QString msg = e.message;
        msg.replace(QLatin1Char(','), QLatin1Char(';'));
        out << e.ts << ','
            << EventModel::levelText(e.level) << ','
            << e.deviceId << ','
            << (e.doorNo > 0 ? QString::number(e.doorNo) : QStringLiteral("-")) << ','
            << EventModel::typeText(e.type) << ','
            << msg << ','
            << (e.acked ? QStringLiteral("已确认") : QStringLiteral("待确认")) << '\n';
    }
    file.close();
    emit toastRequested(QStringLiteral("已导出 %1 条事件到 %2").arg(m_eventModel->rowCount()).arg(path),
                        QStringLiteral("info"));
}
