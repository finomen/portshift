#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);

    // Set application info for QSettings
    QCoreApplication::setOrganizationName("PortShift");
    QCoreApplication::setApplicationName("PortShift");

    // Create main window (hidden, just for tray icon)
    MainWindow w;

    return QApplication::exec();
}
