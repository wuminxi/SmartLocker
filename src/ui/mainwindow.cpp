#include "mainwindow.h"

#include "core/commandmodel.h"
#include "core/devicemodel.h"
#include "core/eventmodel.h"
#include "core/lockermodel.h"
#include "core/lockerservice.h"
#include "core/logmodel.h"
#include "net/serverworker.h"
#include "theme.h"
#include "ui/pagedashboard.h"
#include "ui/pageevents.h"
#include "ui/pagelockers.h"
#include "ui/pagelogs.h"
#include "ui/pagepickup.h"
#include "ui/pagestats.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // ---- 数据层 ----
    const QString dataDir = QApplication::applicationDirPath() + QStringLiteral("/data");
    QDir().mkpath(dataDir);
    QString dbError;
    if (!m_db.open(dataDir + QStringLiteral("/smartlocker.db"), &dbError)) {
        qCritical() << "数据库打开失败:" << dbError;
    }

    // ---- 模型 ----
    m_deviceModel = new DeviceModel(this);
    m_lockerModel = new LockerModel(this);
    m_eventModel = new EventModel(this);
    m_logModel = new LogModel(this);
    m_commandModel = new CommandModel(this);

    // ---- 业务层（先于界面创建，界面构造时即可连接其信号）----
    m_service = new LockerService(&m_db, this);

    setupUi();
    setupService();

    auto reloadEvents = [this] {
        m_eventModel->setEvents(m_db.loadEvents(300));
    };
    reloadEvents();

    connect(m_service, &LockerService::devicesChanged, this, &MainWindow::onDevicesChanged);
    connect(m_service, &LockerService::eventRaised, this, &MainWindow::onEventRaised);
    connect(m_service, &LockerService::toast, this, &MainWindow::showToast);
    connect(m_service, &LockerService::commandUpdated, this,
            [this](qint64 id, const QString &status) {
                // 新命令先落表，再更新状态，保证「命令下发记录」实时可见
                if (m_commandModel->rowCount() == 0
                    || m_commandModel->commandAt(0).id != id) {
                    if (!m_commandModel->containsCommand(id))
                        m_commandModel->setCommands(m_db.recentCommands(50));
                }
                m_commandModel->updateStatus(id, status, 0);
                if (status == QLatin1String("ok"))
                    showToast(QStringLiteral("柜机应答：开柜成功"), QStringLiteral("info"));
                else if (status == QLatin1String("timeout"))
                    showToast(QStringLiteral("命令超时，已记录告警"), QStringLiteral("critical"));
                else if (status == QLatin1String("failed"))
                    showToast(QStringLiteral("柜机返回执行失败"), QStringLiteral("warning"));
            });

    onDevicesChanged();
    showToast(QStringLiteral("系统已启动，TCP 监听端口 %1").arg(m_port), QStringLiteral("info"));
}

MainWindow::~MainWindow()
{
    shutdown();
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("智能快递柜状态监控与管理系统"));
    resize(1360, 820);
    setStyleSheet(theme::styleSheet());

    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("root"));
    setCentralWidget(root);

    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ---- 左侧导航 ----
    auto *sidebar = new QWidget(root);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(210);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 18, 0, 14);
    sideLayout->setSpacing(8);

    auto *brandBox = new QWidget(sidebar);
    auto *brandRow = new QHBoxLayout(brandBox);
    brandRow->setContentsMargins(18, 0, 14, 12);
    brandRow->setSpacing(10);

    auto *brandBadge = new QLabel(brandBox);
    brandBadge->setObjectName(QStringLiteral("brandBadge"));
    brandBadge->setFixedSize(38, 38);
    brandBadge->setAlignment(Qt::AlignCenter);
    brandBadge->setPixmap(theme::pixmap(QStringLiteral("lock-keyhole"), QStringLiteral("#FFFFFF"), 21));

    auto *brandText = new QVBoxLayout;
    brandText->setSpacing(1);
    auto *brand = new QLabel(QStringLiteral("SmartLocker"), brandBox);
    brand->setObjectName(QStringLiteral("brandTitle"));
    auto *brandSub = new QLabel(QStringLiteral("智能快递柜监控平台"), brandBox);
    brandSub->setObjectName(QStringLiteral("brandSub"));
    brandText->addWidget(brand);
    brandText->addWidget(brandSub);

    brandRow->addWidget(brandBadge);
    brandRow->addLayout(brandText, 1);
    sideLayout->addWidget(brandBox);

    m_nav = new QListWidget(sidebar);
    m_nav->setObjectName(QStringLiteral("nav"));
    m_nav->setIconSize(QSize(18, 18));
    m_nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->addItem(QStringLiteral(" 运行总览"));
    m_nav->addItem(QStringLiteral(" 柜机与格口"));
    m_nav->addItem(QStringLiteral(" 取件开柜"));
    m_nav->addItem(QStringLiteral(" 事件告警"));
    m_nav->addItem(QStringLiteral(" 通信日志"));
    m_nav->addItem(QStringLiteral(" 统计分析"));
    sideLayout->addWidget(m_nav, 1);

    // 侧边栏底部：版本信息小卡
    auto *foot = new QFrame(sidebar);
    foot->setObjectName(QStringLiteral("sidebarFoot"));
    auto *footLayout = new QVBoxLayout(foot);
    footLayout->setContentsMargins(14, 10, 14, 10);
    footLayout->setSpacing(3);
    auto *footTitle = new QLabel(QStringLiteral("运行环境"), foot);
    footTitle->setObjectName(QStringLiteral("sidebarFootText"));
    auto *footValue = new QLabel(QStringLiteral("Qt 6.11 · MinGW 64"), foot);
    footValue->setObjectName(QStringLiteral("sidebarFootText"));
    auto *verLabel = new QLabel(QStringLiteral("版本 1.0.0 · TCP :9100"), foot);
    verLabel->setObjectName(QStringLiteral("sidebarFootText"));
    footLayout->addWidget(footTitle);
    footLayout->addWidget(footValue);
    footLayout->addWidget(verLabel);
    auto *footWrap = new QWidget(sidebar);
    auto *footWrapLayout = new QHBoxLayout(footWrap);
    footWrapLayout->setContentsMargins(14, 0, 14, 0);
    footWrapLayout->addWidget(foot);
    sideLayout->addWidget(footWrap);

    rootLayout->addWidget(sidebar);

    // ---- 右侧主区域 ----
    auto *mainArea = new QWidget(root);
    auto *mainLayout = new QVBoxLayout(mainArea);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    auto *header = new QWidget(mainArea);
    header->setObjectName(QStringLiteral("header"));
    header->setFixedHeight(70);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 10, 20, 10);

    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(0);
    m_pageTitle = new QLabel(QStringLiteral("运行总览"), header);
    m_pageTitle->setObjectName(QStringLiteral("pageTitle"));
    m_pageSub = new QLabel(QStringLiteral("柜机接入状态、格口占用与实时事件"), header);
    m_pageSub->setObjectName(QStringLiteral("pageSub"));
    titleBox->addWidget(m_pageTitle);
    titleBox->addWidget(m_pageSub);
    headerLayout->addLayout(titleBox);
    headerLayout->addStretch();

    m_pillPort = ui::pill(QStringLiteral("<span style='color:#2F6FED'>●</span>&nbsp;监听 :9100"), header);
    m_pillOnline = ui::pill(QStringLiteral("<span style='color:#0F9D68'>●</span>&nbsp;在线柜机 0"), header);
    m_pillAlert = ui::pill(QStringLiteral("<span style='color:#B6C0CE'>●</span>&nbsp;待确认告警 0"), header);
    m_pillClock = ui::pill(QStringLiteral("--:--:--"), header);
    headerLayout->addWidget(m_pillPort);
    headerLayout->addSpacing(8);
    headerLayout->addWidget(m_pillOnline);
    headerLayout->addSpacing(8);
    headerLayout->addWidget(m_pillAlert);
    headerLayout->addSpacing(8);
    headerLayout->addWidget(m_pillClock);
    mainLayout->addWidget(header);

    m_stack = new QStackedWidget(mainArea);
    m_dashboardPage = new DashboardPage(m_service, m_deviceModel, m_eventModel, m_stack);
    m_lockersPage = new LockersPage(m_service, m_deviceModel, m_lockerModel, m_stack);
    m_pickupPage = new PickupPage(m_service, m_commandModel, m_stack);
    m_eventsPage = new EventsPage(m_service, &m_db, m_eventModel, m_deviceModel, m_stack);
    m_logsPage = new LogsPage(&m_db, m_logModel, m_stack);
    m_statsPage = new StatsPage(m_service, &m_db, m_stack);

    m_stack->addWidget(m_dashboardPage);
    m_stack->addWidget(m_lockersPage);
    m_stack->addWidget(m_pickupPage);
    m_stack->addWidget(m_eventsPage);
    m_stack->addWidget(m_logsPage);
    m_stack->addWidget(m_statsPage);
    mainLayout->addWidget(m_stack, 1);

    m_toast = new QLabel(mainArea);
    m_toast->setObjectName(QStringLiteral("toast"));
    m_toast->setVisible(false);
    auto *toastRow = new QWidget(mainArea);
    auto *toastLayout = new QHBoxLayout(toastRow);
    toastLayout->setContentsMargins(20, 6, 20, 12);
    toastLayout->addWidget(m_toast);
    toastLayout->addStretch();
    mainLayout->addWidget(toastRow);

    rootLayout->addWidget(mainArea, 1);

    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(4000);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QLabel::hide);

    m_clockTimer = new QTimer(this);
    m_clockTimer->setInterval(1000);
    connect(m_clockTimer, &QTimer::timeout, this, &MainWindow::tickClock);
    m_clockTimer->start();
    tickClock();

    connect(m_nav, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    connect(m_lockersPage, &LockersPage::toastRequested, this, &MainWindow::showToast);
    connect(m_pickupPage, &PickupPage::toastRequested, this, &MainWindow::showToast);
    connect(m_eventsPage, &EventsPage::toastRequested, this, &MainWindow::showToast);
    connect(m_logsPage, &LogsPage::toastRequested, this, &MainWindow::showToast);

    m_nav->setCurrentRow(0);
    updateNavIcons();
}

void MainWindow::updateNavIcons()
{
    static const QStringList icons{QStringLiteral("layout-dashboard"), QStringLiteral("grid-2x2"),
                                   QStringLiteral("key-round"), QStringLiteral("bell-ring"),
                                   QStringLiteral("scroll-text"), QStringLiteral("chart-column")};
    const int current = m_nav->currentRow();
    for (int i = 0; i < m_nav->count() && i < icons.size(); ++i) {
        const QString color = (i == current) ? QStringLiteral("#FFFFFF") : QStringLiteral("#93A8C2");
        m_nav->item(i)->setIcon(theme::icon(icons.at(i), color, 18));
    }
}

void MainWindow::setupService()
{
    // 通信层：ServerWorker 运行在独立线程，避免网络收发阻塞界面
    m_worker = new ServerWorker;
    m_worker->moveToThread(&m_workerThread);

    connect(&m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &ServerWorker::messageReceived, m_service, &LockerService::onMessageReceived,
            Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::deviceConnected, m_service, &LockerService::onDeviceConnected,
            Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::deviceDisconnected, m_service,
            &LockerService::onDeviceDisconnected, Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::messageRejected, m_service, &LockerService::onMessageRejected,
            Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::frameLogged, this, &MainWindow::onFrameForLog,
            Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::listening, this, &MainWindow::onListening,
            Qt::QueuedConnection);
    connect(m_worker, &ServerWorker::listenFailed, this, &MainWindow::onListenFailed,
            Qt::QueuedConnection);

    // 业务层 → 通信层：命令下发
    connect(m_service, &LockerService::sendFrameRequested, m_worker, &ServerWorker::sendFrame,
            Qt::QueuedConnection);

    m_workerThread.start();
    QMetaObject::invokeMethod(m_worker, "start", Qt::QueuedConnection, Q_ARG(quint16, m_port));
}

void MainWindow::shutdown()
{
    if (!m_worker)
        return;
    if (m_workerThread.isRunning()) {
        QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
        m_workerThread.quit();
        m_workerThread.wait(3000);
    }
    m_worker = nullptr;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    shutdown();
    QMainWindow::closeEvent(event);
}

void MainWindow::onNavChanged(int row)
{
    static const QStringList titles{
        QStringLiteral("运行总览"), QStringLiteral("柜机与格口"), QStringLiteral("取件开柜"),
        QStringLiteral("事件告警"), QStringLiteral("通信日志"), QStringLiteral("统计分析")};
    static const QStringList subs{
        QStringLiteral("柜机接入状态、格口占用与实时事件"),
        QStringLiteral("格口状态网格、存件登记与远程开柜"),
        QStringLiteral("取件码校验、命令下发与应答回显"),
        QStringLiteral("告警确认、等级筛选与记录导出"),
        QStringLiteral("上下行报文留证与原始 JSON 查看"),
        QStringLiteral("格口状态分布与开柜趋势统计")};

    if (row < 0 || row >= titles.size())
        return;
    m_stack->setCurrentIndex(row);
    m_pageTitle->setText(titles.at(row));
    m_pageSub->setText(subs.at(row));
    updateNavIcons();

    if (row == 1)
        m_lockersPage->refreshDeviceList();
    else if (row == 3)
        m_eventsPage->reload();
    else if (row == 4)
        m_logsPage->reload();
    else if (row == 5)
        m_statsPage->refreshCharts();
}

void MainWindow::onDevicesChanged()
{
    m_deviceModel->setDevices(m_service->devices());
    refreshPills();
    m_dashboardPage->refreshAll();
    m_lockersPage->refreshDeviceList();
}

void MainWindow::onEventRaised(const EventRecord &)
{
    // 总览页自行连接 eventRaised 追加列表项，此处只刷新顶部统计，避免重复插入
    refreshPills();
}

void MainWindow::onListening(quint16 port)
{
    m_port = port;
    m_pillPort->setText(QStringLiteral("<span style='color:#2F6FED'>●</span>&nbsp;监听 :%1").arg(port));
    showToast(QStringLiteral("TCP 服务已启动，监听端口 %1").arg(port), QStringLiteral("info"));
}

void MainWindow::onListenFailed(const QString &reason)
{
    m_pillPort->setText(QStringLiteral("<span style='color:#D14343'>●</span>&nbsp;监听失败"));
    showToast(QStringLiteral("端口监听失败：%1").arg(reason), QStringLiteral("critical"));
}

void MainWindow::onFrameForLog(const QString &direction, const QString &deviceId,
                               const QString &msgType, const QByteArray &raw, bool ok)
{
    m_db.addLog(direction, deviceId, msgType, raw, ok);
    m_logsPage->appendLog(direction, deviceId, msgType, raw, ok);
}

void MainWindow::showToast(const QString &message, const QString &level)
{
    QString bg = QStringLiteral("#E8F1FB");
    QString fg = QStringLiteral("#1F6FB2");
    if (level == QLatin1String("critical")) {
        bg = QStringLiteral("#FDECEA");
        fg = QStringLiteral("#C0392B");
    } else if (level == QLatin1String("warning")) {
        bg = QStringLiteral("#FFF7E6");
        fg = QStringLiteral("#B9770B");
    } else if (level == QLatin1String("info")) {
        bg = QStringLiteral("#E9F7EF");
        fg = QStringLiteral("#189A5B");
    }
    m_toast->setStyleSheet(
        QStringLiteral("border-radius:8px;padding:9px 16px;font-weight:600;background:%1;color:%2;")
            .arg(bg, fg));
    m_toast->setText(message);
    m_toast->setVisible(true);
    m_toastTimer->start();
    statusBar()->showMessage(message, 4000);
}

void MainWindow::refreshPills()
{
    const int online = m_service->onlineDeviceCount();
    m_pillOnline->setText(QStringLiteral("<span style='color:%1'>●</span>&nbsp;在线柜机 %2")
                              .arg(online > 0 ? QStringLiteral("#0F9D68") : QStringLiteral("#B6C0CE"))
                              .arg(online));
    const int alert = m_db.unackedEventCount();
    m_pillAlert->setText(QStringLiteral("<span style='color:%1'>●</span>&nbsp;待确认告警 %2")
                             .arg(alert > 0 ? QStringLiteral("#D14343") : QStringLiteral("#B6C0CE"))
                             .arg(alert));
    if (alert > 0) {
        m_pillAlert->setStyleSheet(
            QStringLiteral("background:#FEF2F2;border:1px solid #F5C9C6;border-radius:12px;"
                           "padding:4px 12px;font-size:11px;color:#C0392B;"));
    } else {
        m_pillAlert->setStyleSheet(QString());
    }
}

void MainWindow::tickClock()
{
    m_pillClock->setText(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
}

void MainWindow::runPickupDemo(const QString &code)
{
    if (m_pickupPage)
        m_pickupPage->pickupCode(code);
}

QStringList MainWindow::exportPageShots(const QString &dir)
{
    QStringList files;
    if (!QDir().mkpath(dir))
        return files;

    static const QStringList names = {
        QStringLiteral("01-运行总览"), QStringLiteral("02-柜机与格口"), QStringLiteral("03-取件开柜"),
        QStringLiteral("04-事件告警"), QStringLiteral("05-通信日志"), QStringLiteral("06-统计分析")};

    const int rows = m_nav->count();
    statusBar()->hide();
    if (m_toast)
        m_toast->hide();
    for (int i = 0; i < rows && i < names.size(); ++i) {
        m_nav->setCurrentRow(i);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
        const QString path = QDir(dir).filePath(names.at(i) + QStringLiteral(".png"));
        if (grab().save(path, "PNG"))
            files << path;
    }
    m_nav->setCurrentRow(0);
    QCoreApplication::processEvents();
    return files;
}
