#ifndef THEME_H
#define THEME_H

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>
#include <QString>

// 全局视觉规范：浅色管理后台风格，统一圆角、间距与强调色，
// 保证六个页面的信息层次和视觉风格一致。
namespace theme {

inline QString styleSheet()
{
    return QStringLiteral(R"(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", sans-serif;
    font-size: 13px;
    color: #25313F;
}
QWidget#root {
    background: #F4F6F9;
}
QWidget#sidebar {
    background: #FFFFFF;
    border-right: 1px solid #E3E8EF;
}
QLabel#brandTitle {
    font-size: 17px;
    font-weight: 700;
    color: #16243B;
}
QLabel#brandSub {
    font-size: 11px;
    color: #8A96A8;
}
QListWidget#nav {
    border: none;
    background: transparent;
    outline: none;
    padding: 6px 8px;
}
QListWidget#nav::item {
    height: 40px;
    border-radius: 8px;
    padding-left: 14px;
    color: #4A5A6E;
    margin-bottom: 4px;
}
QListWidget#nav::item:hover {
    background: #F0F4FA;
}
QListWidget#nav::item:selected {
    background: #E8F1FB;
    color: #1F6FB2;
    font-weight: 600;
}
QWidget#header {
    background: #FFFFFF;
    border-bottom: 1px solid #E3E8EF;
}
QLabel#pageTitle {
    font-size: 18px;
    font-weight: 700;
    color: #16243B;
}
QLabel#pageSub {
    font-size: 12px;
    color: #8A96A8;
}
QFrame#card {
    background: #FFFFFF;
    border: 1px solid #E3E8EF;
    border-radius: 10px;
}
QFrame#statCard {
    background: #FFFFFF;
    border: 1px solid #E3E8EF;
    border-radius: 10px;
}
QLabel#statValue {
    font-size: 26px;
    font-weight: 700;
    color: #16243B;
}
QLabel#statLabel {
    font-size: 12px;
    color: #8A96A8;
}
QLabel#statHint {
    font-size: 11px;
    color: #A6B1C2;
}
QLabel#sectionTitle {
    font-size: 14px;
    font-weight: 600;
    color: #25313F;
}
QPushButton {
    background: #FFFFFF;
    border: 1px solid #D5DDE8;
    border-radius: 6px;
    padding: 6px 14px;
    color: #33445C;
}
QPushButton:hover {
    border-color: #1F6FB2;
    color: #1F6FB2;
}
QPushButton:disabled {
    color: #B6C0CE;
    border-color: #E3E8EF;
    background: #F7F9FC;
}
QPushButton#primary {
    background: #1F6FB2;
    border: 1px solid #1F6FB2;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#primary:hover {
    background: #1A5E97;
}
QPushButton#danger {
    background: #FFFFFF;
    border: 1px solid #E0B4AE;
    color: #C0392B;
}
QPushButton#danger:hover {
    background: #FDF2F0;
}
QLineEdit, QComboBox, QSpinBox {
    background: #FFFFFF;
    border: 1px solid #D5DDE8;
    border-radius: 6px;
    padding: 6px 10px;
    min-height: 20px;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus {
    border-color: #1F6FB2;
}
QLineEdit#codeInput {
    font-size: 22px;
    font-weight: 700;
    letter-spacing: 6px;
    padding: 10px 14px;
    color: #16243B;
}
QTableView {
    background: #FFFFFF;
    border: none;
    gridline-color: #EEF2F7;
    selection-background-color: #E8F1FB;
    selection-color: #16243B;
    alternate-background-color: #FAFBFD;
}
QTableView::item {
    padding: 6px 8px;
    border-bottom: 1px solid #F1F4F8;
}
QHeaderView::section {
    background: #F7F9FC;
    color: #5A6B80;
    border: none;
    border-bottom: 1px solid #E3E8EF;
    padding: 8px;
    font-weight: 600;
}
QTextEdit, QPlainTextEdit {
    background: #0F1A28;
    color: #D7E3F1;
    border: 1px solid #1E2E44;
    border-radius: 8px;
    font-family: "Consolas", "Cascadia Mono", monospace;
    font-size: 12px;
    padding: 8px;
}
QListWidget#eventList {
    border: none;
    background: transparent;
    outline: none;
}
QListWidget#eventList::item {
    border-bottom: 1px solid #F1F4F8;
    padding: 8px 6px;
}
QLabel#toast {
    border-radius: 8px;
    padding: 9px 16px;
    font-weight: 600;
    background: #E8F1FB;
    color: #1F6FB2;
}
QLabel#pill {
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 11px;
    background: #EEF2F7;
    color: #5A6B80;
}
QScrollArea {
    border: none;
    background: transparent;
}
QSplitter::handle {
    background: #EDF1F6;
}
QSplitter::handle:horizontal { width: 4px; }
QSplitter::handle:vertical { height: 4px; }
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
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);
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
    return label;
}

} // namespace ui

#endif // THEME_H
