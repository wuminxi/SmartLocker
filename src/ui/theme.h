#ifndef THEME_H
#define THEME_H

#include <QFile>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include <QString>

// 全局视觉规范：深色导航 + 浅色内容区的管理后台风格，
// 统一圆角、间距、描边与强调色，并用同一套线性图标保证六个页面的一致性。
namespace theme {

// 强调色（与 QSS 中保持一致，供 C++ 侧着色使用）
inline QString primary() { return QStringLiteral("#2F6FED"); }
inline QString success() { return QStringLiteral("#0F9D68"); }
inline QString warning() { return QStringLiteral("#C77B12"); }
inline QString danger() { return QStringLiteral("#D14343"); }
inline QString muted() { return QStringLiteral("#7A8BA3"); }

// 从 qrc 中的 lucide 线性图标按指定颜色渲染为位图
inline QPixmap pixmap(const QString &name, const QString &color, int size, qreal dpr = 2.0)
{
    QFile file(QStringLiteral(":/res/icons/%1.svg").arg(name));
    if (!file.open(QIODevice::ReadOnly))
        return QPixmap();
    QString svg = QString::fromUtf8(file.readAll());
    svg.replace(QStringLiteral("currentColor"), color);

    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pm(QSize(size, size) * dpr);
    pm.fill(Qt::transparent);
    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&painter);
    painter.end();
    pm.setDevicePixelRatio(dpr);
    return pm;
}

inline QIcon icon(const QString &name, const QString &color, int size = 18)
{
    return QIcon(pixmap(name, color, size));
}

inline QString styleSheet()
{
    return QStringLiteral(R"(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", sans-serif;
    font-size: 13px;
    color: #22303F;
}
QWidget#root {
    background: #EEF2F9;
}
QWidget#sidebar {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                                stop:0 #17273F, stop:1 #0E1A2B);
    border: none;
}
QLabel#brandBadge {
    background: rgba(255, 255, 255, 0.12);
    border-radius: 10px;
}
QLabel#brandTitle {
    font-size: 18px;
    font-weight: 700;
    color: #FFFFFF;
}
QLabel#brandSub {
    font-size: 11px;
    color: #8FA6C2;
}
QFrame#sidebarFoot {
    background: rgba(255, 255, 255, 0.06);
    border-radius: 10px;
}
QLabel#sidebarFootText {
    font-size: 11px;
    color: #9DB0C9;
}
QListWidget#nav {
    border: none;
    background: transparent;
    outline: none;
    padding: 4px 10px;
}
QListWidget#nav::item {
    height: 42px;
    border-radius: 10px;
    border-left: 3px solid transparent;
    padding-left: 11px;
    color: #B7C7DA;
    margin-bottom: 4px;
}
QListWidget#nav::item:hover {
    background: rgba(255, 255, 255, 0.07);
    color: #EAF1FA;
}
QListWidget#nav::item:selected {
    background: rgba(47, 111, 237, 0.28);
    border-left: 3px solid #6BA0FF;
    color: #FFFFFF;
    font-weight: 600;
}
QWidget#header {
    background: #FFFFFF;
    border-bottom: 1px solid #E4EBF5;
}
QLabel#pageTitle {
    font-size: 19px;
    font-weight: 700;
    color: #14243C;
}
QLabel#pageSub {
    font-size: 12px;
    color: #8697AC;
}
QFrame#card {
    background: #FFFFFF;
    border: 1px solid #E7EEF8;
    border-radius: 14px;
}
QFrame#statCard {
    background: #FFFFFF;
    border: 1px solid #E7EEF8;
    border-radius: 14px;
}
QLabel#statValue {
    font-size: 27px;
    font-weight: 700;
    color: #14243C;
}
QLabel#statLabel {
    font-size: 12px;
    color: #6C7F97;
}
QLabel#statHint {
    font-size: 11px;
    color: #A3B2C6;
}
QLabel#statBadge {
    border-radius: 11px;
}
QLabel#sectionTitle {
    font-size: 14px;
    font-weight: 600;
    color: #22303F;
}
QPushButton {
    background: #FFFFFF;
    border: 1px solid #D8E1EE;
    border-radius: 8px;
    padding: 6px 16px;
    min-height: 22px;
    color: #35475E;
}
QPushButton:hover {
    border-color: #2F6FED;
    color: #2F6FED;
    background: #F7FAFF;
}
QPushButton:pressed {
    background: #EDF4FF;
}
QPushButton:disabled {
    color: #BCC7D6;
    border-color: #E7EEF8;
    background: #F8FAFD;
}
QPushButton#primary {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                                stop:0 #3D7BF5, stop:1 #2A62DA);
    border: 1px solid #2A62DA;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#primary:hover {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                                stop:0 #4B87FB, stop:1 #316BDF);
    color: #FFFFFF;
}
QPushButton#danger {
    background: #FFFFFF;
    border: 1px solid #EFC3BE;
    color: #C0392B;
}
QPushButton#danger:hover {
    background: #FEF4F3;
    border-color: #D14343;
    color: #D14343;
}
QLineEdit, QComboBox, QSpinBox {
    background: #FFFFFF;
    border: 1px solid #D8E1EE;
    border-radius: 8px;
    padding: 6px 12px;
    min-height: 20px;
    selection-background-color: #D9E7FF;
}
QLineEdit:hover, QComboBox:hover, QSpinBox:hover {
    border-color: #B9C9DE;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus {
    border-color: #2F6FED;
}
QComboBox::drop-down {
    border: none;
    width: 22px;
}
QComboBox QAbstractItemView {
    border: 1px solid #E4EBF5;
    border-radius: 8px;
    background: #FFFFFF;
    selection-background-color: #EDF4FF;
    selection-color: #1B4FCC;
    outline: none;
}
QLineEdit#codeInput {
    font-size: 24px;
    font-weight: 700;
    letter-spacing: 8px;
    padding: 12px 16px;
    color: #14243C;
    border: 1px solid #D8E1EE;
    background: #FBFCFE;
}
QLineEdit#codeInput:focus {
    border: 1px solid #2F6FED;
    background: #FFFFFF;
}
QTableView {
    background: #FFFFFF;
    border: none;
    font-size: 12px;
    gridline-color: #EEF3FA;
    selection-background-color: #EDF4FF;
    selection-color: #14243C;
    alternate-background-color: #FAFCFF;
}
QTableView::item {
    padding: 6px 8px;
    border-bottom: 1px solid #F2F6FB;
}
QHeaderView::section {
    background: #F6F9FE;
    color: #64748B;
    border: none;
    border-bottom: 1px solid #E7EEF8;
    padding: 8px;
    font-size: 12px;
    font-weight: 600;
}
QTextEdit, QPlainTextEdit {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                                stop:0 #101D2E, stop:1 #0B1522);
    color: #D6E4F4;
    border: 1px solid #1D2E45;
    border-radius: 10px;
    font-family: "Consolas", "Cascadia Mono", monospace;
    font-size: 12px;
    padding: 10px;
    selection-background-color: #24507F;
}
QListWidget#eventList {
    border: none;
    background: transparent;
    outline: none;
}
QListWidget#eventList::item {
    border-bottom: 1px solid #F2F6FB;
    padding: 9px 6px;
}
QLabel#toast {
    border-radius: 10px;
    padding: 9px 18px;
    font-weight: 600;
}
QLabel#pill {
    border-radius: 12px;
    padding: 4px 12px;
    font-size: 11px;
    background: #F4F7FC;
    border: 1px solid #E4EBF5;
    color: #55708C;
}
QLabel#heroHint {
    font-size: 12px;
    color: #7C8FA6;
}
QScrollArea {
    border: none;
    background: transparent;
}
QSplitter::handle {
    background: #E4EBF5;
}
QSplitter::handle:horizontal { width: 6px; }
QSplitter::handle:vertical { height: 6px; }
)");
}

} // namespace theme

namespace ui {

// 统一卡片容器：白色圆角底 + 可选标题
inline QFrame *card(const QString &title = QString(), QWidget *parent = nullptr)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("card"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);
    if (!title.isEmpty()) {
        auto *label = new QLabel(title, frame);
        label->setObjectName(QStringLiteral("sectionTitle"));
        layout->addWidget(label);
    }
    return frame;
}

inline QLabel *pill(const QString &text, QWidget *parent = nullptr)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("pill"));
    label->setMinimumWidth(96);
    label->setAlignment(Qt::AlignCenter);
    return label;
}

// 指标卡左上角的图标徽标：浅色底 + 同色线性图标
inline QLabel *badge(const QString &iconName, const QString &color, const QString &tint,
                     QWidget *parent = nullptr, int size = 40)
{
    auto *label = new QLabel(parent);
    label->setObjectName(QStringLiteral("statBadge"));
    label->setFixedSize(size, size);
    label->setAlignment(Qt::AlignCenter);
    label->setPixmap(theme::pixmap(iconName, color, size / 2));
    label->setStyleSheet(QStringLiteral("background:%1;border-radius:%2px;")
                             .arg(tint)
                             .arg(size / 4));
    return label;
}

} // namespace ui

#endif // THEME_H
