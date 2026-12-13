#include "pagestats.h"

#include "core/database.h"
#include "core/lockerservice.h"
#include "theme.h"

#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPieSeries>
#include <QPieSlice>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QValueAxis>

StatsPage::StatsPage(LockerService *service, Database *db, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_db(db)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(14);

    QFrame *summaryCard = ui::card();
    auto *summaryLayout = new QHBoxLayout;
    m_summary = new QLabel(summaryCard);
    m_summary->setObjectName(QStringLiteral("sectionTitle"));
    summaryLayout->addWidget(m_summary);
    summaryLayout->addStretch();
    summaryCard->layout()->addItem(summaryLayout);
    root->addWidget(summaryCard);

    auto *charts = new QHBoxLayout;
    charts->setSpacing(14);

    QFrame *pieCard = ui::card(QStringLiteral("格口状态分布"));
    m_pieView = new QChartView(pieCard);
    m_pieView->setRenderHint(QPainter::Antialiasing);
    m_pieView->setMinimumHeight(300);
    pieCard->layout()->addWidget(m_pieView);
    charts->addWidget(pieCard, 1);

    QFrame *barCard = ui::card(QStringLiteral("近 12 小时开柜次数"));
    m_barView = new QChartView(barCard);
    m_barView->setRenderHint(QPainter::Antialiasing);
    m_barView->setMinimumHeight(300);
    barCard->layout()->addWidget(m_barView);
    charts->addWidget(barCard, 1);

    root->addLayout(charts, 1);

    connect(m_service, &LockerService::statsDirty, this, &StatsPage::refreshCharts);
    connect(m_service, &LockerService::doorsChanged, this, [this](const QString &) { refreshCharts(); });

    refreshCharts();
}

void StatsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refreshCharts();
}

void StatsPage::refreshCharts()
{
    m_summary->setText(
        QStringLiteral("格口总数 %1 · 已占用 %2 · 空闲 %3 · 今日开柜 %4 次")
            .arg(m_service->totalDoorCount())
            .arg(m_service->occupiedDoorCount())
            .arg(m_service->totalDoorCount() - m_service->occupiedDoorCount())
            .arg(m_db->openCountToday()));
    rebuildPieChart();
    rebuildBarChart();
}

void StatsPage::rebuildPieChart()
{
    auto *series = new QPieSeries;
    const QVector<StatusCount> counts = m_db->doorStateCounts();

    int idle = 0, occupied = 0, fault = 0, other = 0;
    for (const StatusCount &s : counts) {
        if (s.state == QLatin1String(proto::door::Idle))
            idle += s.count;
        else if (s.state == QLatin1String(proto::door::Occupied))
            occupied += s.count;
        else if (s.state == QLatin1String(proto::door::Fault))
            fault += s.count;
        else
            other += s.count;
    }
    if (idle + occupied + fault + other == 0) {
        series->append(QStringLiteral("暂无数据"), 1);
    } else {
        series->append(QStringLiteral("空闲 %1").arg(idle), idle);
        series->append(QStringLiteral("占用 %1").arg(occupied), occupied);
        series->append(QStringLiteral("故障 %1").arg(fault), fault);
        if (other > 0)
            series->append(QStringLiteral("其他 %1").arg(other), other);
    }

    const QList<QColor> palette{QColor(0x2F, 0x6F, 0xED), QColor(0xF2, 0xA0, 0x3A),
                                QColor(0xD9, 0x4B, 0x3F), QColor(0x8E, 0x9B, 0xB0)};
    int i = 0;
    for (QPieSlice *slice : series->slices()) {
        slice->setLabelVisible(true);
        slice->setLabelPosition(QPieSlice::LabelOutside);
        slice->setLabelColor(QColor(0x3A, 0x4A, 0x60));
        slice->setBrush(palette.at(i % palette.size()));
        slice->setBorderColor(Qt::white);
        slice->setBorderWidth(2);
        ++i;
    }

    auto *chart = new QChart;
    chart->addSeries(series);
    chart->setTitle(QString());
    chart->legend()->setAlignment(Qt::AlignBottom);
    chart->legend()->setLabelColor(QColor(0x4A, 0x5A, 0x70));
    chart->setBackgroundRoundness(0);
    chart->setBackgroundBrush(Qt::white);
    chart->setMargins(QMargins(4, 4, 4, 4));
    // 环形图：中间留白，视觉更轻
    series->setHoleSize(0.42);
    m_pieView->setChart(chart);
}

void StatsPage::rebuildBarChart()
{
    const QVector<HourCount> buckets = m_db->openCountByHour(12);
    auto *set = new QBarSet(QStringLiteral("开柜次数"));
    set->setColor(QColor(0x2F, 0x6F, 0xED));
    set->setBorderColor(QColor(0x25, 0x58, 0xC4));

    QStringList categories;
    int maxValue = 1;
    for (const HourCount &h : buckets) {
        *set << h.count;
        // 只显示小时数字，避免 12 个 "HH:00" 标签在窄图里被截断
        categories << h.hour.left(2);
        maxValue = qMax(maxValue, h.count);
    }

    auto *series = new QBarSeries;
    series->append(set);
    series->setLabelsVisible(true);

    auto *chart = new QChart;
    chart->addSeries(series);
    chart->setBackgroundRoundness(0);
    chart->setBackgroundBrush(Qt::white);
    chart->legend()->setVisible(false);
    chart->setMargins(QMargins(4, 4, 4, 4));

    auto *axisX = new QBarCategoryAxis;
    axisX->append(categories);
    axisX->setLabelsAngle(0);
    axisX->setTitleText(QStringLiteral("时段（小时）"));
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis;
    axisY->setRange(0, maxValue + 1);
    axisY->setLabelFormat(QStringLiteral("%d"));
    axisY->setTickCount(qMin(maxValue + 2, 6));
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    m_barView->setChart(chart);
}
