#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QKeySequence>

class SettingsDialog;
class QHotkey;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void showSettings();
    void switchInput();
    void onTrayIconActivated(QSystemTrayIcon::ActivationReason reason);
    void onHotkeyChanged(const QKeySequence &sequence);
    void pollMonitorInput();

private:
    void setupTrayIcon();
    void loadSettings();
    void saveSettings();
    void registerHotkey(const QKeySequence &sequence);
    void setupInputPolling();

    QSystemTrayIcon *trayIcon;
    QMenu *trayMenu;
    QAction *settingsAction;
    QAction *exitAction;
    SettingsDialog *settingsDialog;
    QHotkey *globalHotkey;
    QTimer *pollTimer;
    quint8 lastKnownInput;
};

#endif // MAINWINDOW_H
