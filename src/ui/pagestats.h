#ifndef PAGESTATS_H
#define PAGESTATS_H

#include <QWidget>

class LockerService;
class Database;
class QChartView;
class QLabel;

// 统计分析页：格口状态分布（饼图）与近 12 小时开柜次数（柱状图）
class StatsPage : public QWidget
{
    Q_OBJECT
public:
    StatsPage(LockerService *service, Database *db, QWidget *parent = nullptr);

public slots:
    void refreshCharts();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void rebuildPieChart();
    void rebuildBarChart();

    LockerService *m_service = nullptr;
    Database *m_db = nullptr;
    QChartView *m_pieView = nullptr;
    QChartView *m_barView = nullptr;
    QLabel *m_summary = nullptr;
};

#endif // PAGESTATS_H
