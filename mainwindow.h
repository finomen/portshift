#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QKeySequence>

class SettingsDialog;
class QHotkey;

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

private:
    void setupTrayIcon();
    void loadSettings();
    void saveSettings();
    void registerHotkey(const QKeySequence &sequence);

    QSystemTrayIcon *trayIcon;
    QMenu *trayMenu;
    QAction *settingsAction;
    QAction *exitAction;
    SettingsDialog *settingsDialog;
    QHotkey *globalHotkey;
};

#endif // MAINWINDOW_H
