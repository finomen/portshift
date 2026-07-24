#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeySequenceEdit>
#include <QSettings>
#include <QCheckBox>
#include <QComboBox>

class QHotkey;

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog() override;

signals:
    void hotkeyChanged(const QKeySequence &sequence);

private slots:
    void onChangeHotkey();
    void onAddInput();
    void onRemoveInput();
    void onMoveInputUp();
    void onMoveInputDown();
    void onQueryMonitor();
    void onWakeDisplayToggled(bool checked);
    void onInputListChanged();
    void saveSettings();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void loadSettings();
    void setupUI();
    void stopRecording();
    void updateCurrentInputCombo();

    QLabel *hotkeyLabel;
    QPushButton *changeHotkeyButton;
    QListWidget *inputList;
    QPushButton *addButton;
    QPushButton *removeButton;
    QPushButton *upButton;
    QPushButton *downButton;
    QPushButton *queryButton;
    QPushButton *saveButton;
    QPushButton *cancelButton;

    QCheckBox *wakeDisplayCheckbox;
    QComboBox *currentInputCombo;
    QLabel *currentInputLabel;

    QKeySequence currentHotkey;
    bool recordingHotkey;
    QSettings settings;
};

#endif // SETTINGSDIALOG_H
