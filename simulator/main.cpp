#include "simulatorwindow.h"

#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("LockerSimulator"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    SimulatorWindow window;
    window.show();
    return app.exec();
}
