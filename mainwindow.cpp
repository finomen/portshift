#include "mainwindow.h"
#include "settingsdialog.h"
#include "monitorcontrol.h"
#include "displaywakeup.h"
#include <QApplication>
#include <QMessageBox>
#include <QHotkey>
#include <QPixmap>
#include <QPainter>
#include <QStyle>
#include <QSettings>
#include <QDebug>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), trayIcon(nullptr), trayMenu(nullptr), settingsDialog(nullptr),
      globalHotkey(nullptr), pollTimer(nullptr), lastKnownInput(0) {

    // Don't show the main window
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(0, 0);

    setupTrayIcon();
    loadSettings();
    setupInputPolling();
}

MainWindow::~MainWindow() {
    saveSettings();
    if (globalHotkey) {
        globalHotkey->setRegistered(false);
        delete globalHotkey;
    }
    if (pollTimer) {
        pollTimer->stop();
        delete pollTimer;
    }
}

void MainWindow::setupTrayIcon() {
    // Create tray icon
    trayIcon = new QSystemTrayIcon(this);

    // Create a simple icon using QStyle or use SP_ComputerIcon
    QIcon icon = style()->standardIcon(QStyle::SP_ComputerIcon);
    if (icon.isNull()) {
        // Fallback: create a simple pixmap
        QPixmap pixmap(16, 16);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setBrush(QBrush(Qt::darkBlue));
        painter.drawRect(2, 2, 12, 12);
        icon = QIcon(pixmap);
    }
    trayIcon->setIcon(icon);
    trayIcon->setToolTip("PortShift - Monitor Input Switcher");

    // Create tray menu
    trayMenu = new QMenu(this);

    settingsAction = new QAction("Settings", this);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::showSettings);

    exitAction = new QAction("Exit", this);
    connect(exitAction, &QAction::triggered, qApp, &QApplication::quit);

    trayMenu->addAction(settingsAction);
    trayMenu->addSeparator();
    trayMenu->addAction(exitAction);

    trayIcon->setContextMenu(trayMenu);

    connect(trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::onTrayIconActivated);

    trayIcon->show();
}

void MainWindow::showSettings() {
    if (!settingsDialog) {
        settingsDialog = new SettingsDialog(this);
        connect(settingsDialog, &SettingsDialog::hotkeyChanged, this, &MainWindow::onHotkeyChanged);
    }
    settingsDialog->show();
    settingsDialog->raise();
    settingsDialog->activateWindow();
}

void MainWindow::switchInput() {
    MonitorControl::switchInput();
}

void MainWindow::onTrayIconActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::DoubleClick) {
        showSettings();
    }
}

void MainWindow::loadSettings() {
    QSettings settings("PortShift", "PortShift");
    QString hotkeyStr = settings.value("hotkey", "Ctrl+Shift+M").toString();
    registerHotkey(QKeySequence(hotkeyStr));
}

void MainWindow::saveSettings() {
    // Settings are saved in SettingsDialog
}

void MainWindow::registerHotkey(const QKeySequence &sequence) {
    // Unregister old hotkey
    if (globalHotkey) {
        globalHotkey->setRegistered(false);
        delete globalHotkey;
        globalHotkey = nullptr;
    }

    if (sequence.isEmpty()) {
        return;
    }

    // Register new hotkey
    globalHotkey = new QHotkey(sequence, true, this);
    if (globalHotkey->isRegistered()) {
        connect(globalHotkey, &QHotkey::activated, this, &MainWindow::switchInput);
        qDebug() << "Hotkey registered:" << sequence.toString();
    } else {
        qWarning() << "Failed to register hotkey:" << sequence.toString();
        trayIcon->showMessage("PortShift - Hotkey Registration Failed",
                              "Could not register hotkey " + sequence.toString() + ". It may be in use by another application.",
                              QSystemTrayIcon::Warning, 3000);
    }
}

void MainWindow::onHotkeyChanged(const QKeySequence &sequence) {
    registerHotkey(sequence);
}

void MainWindow::setupInputPolling() {
    QSettings settings("PortShift", "PortShift");
    bool wakeEnabled = settings.value("wakeDisplayEnabled", false).toBool();

    if (!wakeEnabled) {
        qDebug() << "Display wake-up not enabled, skipping input polling";
        return;
    }

    int pollInterval = settings.value("pollIntervalMs", 1000).toInt();

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &MainWindow::pollMonitorInput);
    pollTimer->start(pollInterval);

    // Get initial input
    lastKnownInput = MonitorControl::getCurrentMonitorInput(0);
    qDebug() << "Input polling started, interval:" << pollInterval << "ms, current input:" << Qt::hex << lastKnownInput;
}

void MainWindow::pollMonitorInput() {
    quint8 currentInput = MonitorControl::getCurrentMonitorInput(0);

    if (currentInput == 0) {
        // Failed to read, skip this poll
        return;
    }

    // Check if input changed
    if (currentInput != lastKnownInput) {
        qDebug() << "Monitor input changed from" << Qt::hex << lastKnownInput << "to" << currentInput;
        lastKnownInput = currentInput;

        // Update the internal state so toggle works correctly
        QSettings settings("PortShift", "PortShift");
        QStringList inputs = settings.value("inputs", QStringList()).toStringList();

        // Find which index in our input list matches the current input
        QString currentInputHex = QString("0x%1").arg(currentInput, 2, 16, QChar('0')).toUpper();
        for (int i = 0; i < inputs.size(); ++i) {
            if (inputs[i].compare(currentInputHex, Qt::CaseInsensitive) == 0) {
                // Update the current index so next toggle goes to the right input
                settings.setValue("currentInputIndex", i);
                qDebug() << "Updated currentInputIndex to" << i << "for input" << currentInputHex;
                break;
            }
        }

        // Check if this is MY device's input
        QString myInputHex = settings.value("currentDeviceInput", "").toString();

        if (!myInputHex.isEmpty()) {
            bool ok;
            quint8 myInput = myInputHex.toUInt(&ok, 16);

            if (ok && myInput == currentInput) {
                qDebug() << "Monitor switched to my input! Waking display...";
                DisplayWakeup::wakeDisplay();
            }
        }
    }
}
