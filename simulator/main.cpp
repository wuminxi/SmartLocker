#include "simulatorwindow.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QSettings>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("LockerSimulator"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    // 读取 exe 同目录下的 simulator.ini，便于一键演示与自动化联调
    const QString iniPath = QDir(QCoreApplication::applicationDirPath())
                                .filePath(QStringLiteral("simulator.ini"));
    QSettings settings(iniPath, QSettings::IniFormat);

    const QString host = settings.value(QStringLiteral("server/host"), QStringLiteral("127.0.0.1")).toString();
    const int port = settings.value(QStringLiteral("server/port"), 9100).toInt();
    const bool autoConnect = settings.value(QStringLiteral("server/autoConnect"), false).toBool();

    // 与主程序统一的浅色主题，保证界面风格一致
    app.setStyleSheet(QStringLiteral(R"(
QWidget { background: #F5F8FD; color: #22314A; }
QGroupBox {
    background: #FFFFFF; border: 1px solid #E7EEF8; border-radius: 12px;
    margin-top: 14px; padding: 10px 12px 12px 12px; font-weight: 600;
}
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; color: #3A4A60; }
QLineEdit, QSpinBox, QComboBox, QListWidget {
    background: #FFFFFF; border: 1px solid #DDE6F2; border-radius: 8px; padding: 4px 8px;
}
QPushButton {
    background: #FFFFFF; border: 1px solid #DDE6F2; border-radius: 8px;
    padding: 6px 14px; color: #33445C;
}
QPushButton:hover { border-color: #2F6FED; color: #2F6FED; }
QPushButton:pressed { background: #EAF2FE; }
QListWidget::item { padding: 8px 6px; border-radius: 6px; }
QListWidget::item:selected { background: #EDF4FF; color: #1D4ED8; }
QPlainTextEdit { background: #16202F; color: #E3E9F2; border-radius: 10px; border: 1px solid #16202F; }
)"));

    SimulatorWindow window;
    window.setServer(host, static_cast<quint16>(port));
    window.show();

    if (autoConnect) {
        QTimer::singleShot(400, &window, [&window]() { window.connectAllNow(); });
    }

    return app.exec();
}
