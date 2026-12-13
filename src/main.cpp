#include "ui/mainwindow.h"

#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SmartLocker"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    QApplication::setOrganizationName(QStringLiteral("DGUT"));

    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    MainWindow window;
    window.show();
    return app.exec();
}
