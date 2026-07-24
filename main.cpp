#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    // QHotkey relies on the X11 backend for global hotkeys and crashes under the
    // native Wayland plugin (the X11 native interface is null). Force xcb so it
    // runs via XWayland, where the hotkey grabs actually work.
    qputenv("QT_QPA_PLATFORM", "xcb");

    QApplication a(argc, argv);

    // Set application info for QSettings
    QCoreApplication::setOrganizationName("PortShift");
    QCoreApplication::setApplicationName("PortShift");

    // Create main window (hidden, just for tray icon)
    MainWindow w;

    return QApplication::exec();
}
