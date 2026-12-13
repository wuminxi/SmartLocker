#include "pagelogs.h"

#include "core/database.h"
#include "core/logmodel.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QTextEdit>
#include <QVBoxLayout>

LogsPage::LogsPage(Database *db, LogModel *logModel, QWidget *parent)
    : QWidget(parent)
    , m_db(db)
    , m_logModel(logModel)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    QFrame *toolbar = ui::card();
    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    bar->addWidget(new QLabel(QStringLiteral("方向"), toolbar));
    m_directionFilter = new QComboBox(toolbar);
    m_directionFilter->addItem(QStringLiteral("全部"), QStringLiteral("all"));
    m_directionFilter->addItem(QStringLiteral("柜机→主机"), QStringLiteral("RX"));
    m_directionFilter->addItem(QStringLiteral("主机→柜机"), QStringLiteral("TX"));
    bar->addWidget(m_directionFilter);

    bar->addSpacing(8);
    bar->addWidget(new QLabel(QStringLiteral("关键字"), toolbar));
    m_keyword = new QLineEdit(toolbar);
    m_keyword->setPlaceholderText(QStringLiteral("匹配柜机编号、消息类型或报文内容"));
    m_keyword->setClearButtonEnabled(true);
    m_keyword->setMinimumWidth(240);
    bar->addWidget(m_keyword);

    auto *autoScroll = new QCheckBox(QStringLiteral("自动滚动到最新"), toolbar);
    autoScroll->setChecked(true);
    bar->addWidget(autoScroll);
    bar->addStretch();

    m_summary = new QLabel(toolbar);
    m_summary->setObjectName(QStringLiteral("pageSub"));
    bar->addWidget(m_summary);

    auto *btnClear = new QPushButton(QStringLiteral("清空视图"), toolbar);
    bar->addWidget(btnClear);
    toolbar->layout()->addItem(bar);
    root->addWidget(toolbar);

    auto *body = new QHBoxLayout;
    body->setSpacing(12);

    QFrame *tableCard = ui::card(QStringLiteral("报文收发记录"));
    m_table = new QTableView(tableCard);
    m_table->setModel(m_logModel);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(28);
    m_table->horizontalHeader()->setStretchLastSection(false);
    for (int c = 0; c < LogModel::ColumnCount; ++c)
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(LogModel::ColRaw, QHeaderView::Stretch);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    tableCard->layout()->addWidget(m_table);
    body->addWidget(tableCard, 5);

    QFrame *rawCard = ui::card(QStringLiteral("原始报文"));
    m_rawView = new QTextEdit(rawCard);
    m_rawView->setReadOnly(true);
    m_rawView->setPlaceholderText(QStringLiteral("选择左侧任意一条记录，查看完整 JSON 报文"));
    rawCard->layout()->addWidget(m_rawView);
    body->addWidget(rawCard, 3);

    root->addLayout(body, 1);

    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, &LogsPage::onRowSelected);
    connect(m_directionFilter, &QComboBox::currentIndexChanged, this, &LogsPage::onFilterChanged);
    connect(m_keyword, &QLineEdit::textChanged, this, &LogsPage::onFilterChanged);
    connect(btnClear, &QPushButton::clicked, this, &LogsPage::onClearView);
    connect(autoScroll, &QCheckBox::toggled, this, [this](bool on) { m_autoScroll = on; });

    reload();
}

bool LogsPage::matchesFilter(const QString &direction, const QString &text) const
{
    const QString dir = m_directionFilter->currentData().toString();
    if (dir != QStringLiteral("all") && dir != direction)
        return false;
    const QString kw = m_keyword->text().trimmed();
    if (!kw.isEmpty() && !text.contains(kw, Qt::CaseInsensitive))
        return false;
    return true;
}

void LogsPage::reload()
{
    m_logModel->clear();
    const QString dir = m_directionFilter->currentData().toString();
    const QVector<QStringList> rows = m_db->loadLogs(400, dir);
    for (const QStringList &row : rows) {
        if (matchesFilter(row.value(1), row.join(QLatin1Char(' '))))
            m_logModel->appendRow(row);
    }
    m_summary->setText(QStringLiteral("显示 %1 条 · 累计 %2 条")
                           .arg(m_logModel->rowCount())
                           .arg(m_db->logCount()));
    // 默认选中最新一条，右侧直接显示完整报文
    if (m_logModel->rowCount() > 0 && !m_table->currentIndex().isValid())
        m_table->selectRow(0);
}

void LogsPage::appendLog(const QString &direction, const QString &deviceId, const QString &msgType,
                         const QByteArray &raw, bool ok)
{
    const QString text = QString::fromUtf8(raw);
    if (!matchesFilter(direction, QStringLiteral("%1 %2 %3").arg(deviceId, msgType, text)))
        return;

    QStringList row;
    row << proto::currentTimestampString() << direction << deviceId << msgType << text
        << (ok ? QStringLiteral("正常") : QStringLiteral("异常"));
    m_logModel->appendRow(row);

    if (m_autoScroll && m_logModel->rowCount() > 0)
        m_table->scrollToTop();

    m_summary->setText(QStringLiteral("显示 %1 条 · 累计 %2 条")
                           .arg(m_logModel->rowCount())
                           .arg(m_db->logCount()));
}

void LogsPage::onRowSelected(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous)
    if (!current.isValid()) {
        m_rawView->clear();
        return;
    }
    const QStringList row = m_logModel->rowAt(current.row());
    if (row.size() < 5)
        return;
    QString pretty = row.at(4);
    // 尽量格式化为缩进 JSON，便于阅读报文结构
    const QJsonDocument doc = QJsonDocument::fromJson(row.at(4).toUtf8());
    if (!doc.isNull())
        pretty = QString::fromUtf8(doc.toJson(QJsonDocument::Indented));

    m_rawView->setPlainText(
        QStringLiteral("时间：%1\n方向：%2\n柜机：%3\n类型：%4\n\n%5")
            .arg(row.value(0), row.value(1), row.value(2), row.value(3), pretty));
}

void LogsPage::onFilterChanged()
{
    reload();
}

void LogsPage::onClearView()
{
    m_logModel->clear();
    m_rawView->clear();
    m_summary->setText(QStringLiteral("视图已清空（数据库记录仍保留）"));
}
