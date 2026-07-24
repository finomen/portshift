#include "settingsdialog.h"
#include "monitorcontrol.h"
#include <QGroupBox>
#include <QMessageBox>
#include <QInputDialog>
#include <QKeyEvent>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent), recordingHotkey(false), settings("PortShift", "PortShift") {
    setupUI();
    loadSettings();
}

SettingsDialog::~SettingsDialog() {
}

void SettingsDialog::setupUI() {
    setWindowTitle("PortShift Settings");
    setMinimumSize(400, 400);

    auto *mainLayout = new QVBoxLayout(this);

    // Hotkey group
    auto *hotkeyGroup = new QGroupBox("Global Hotkey", this);
    auto *hotkeyLayout = new QVBoxLayout(hotkeyGroup);

    auto *hotkeyDescLabel = new QLabel("Current hotkey for switching monitor input:", this);
    hotkeyLabel = new QLabel("None", this);
    hotkeyLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    hotkeyLabel->setMinimumHeight(30);
    hotkeyLabel->setAlignment(Qt::AlignCenter);

    changeHotkeyButton = new QPushButton("Change Hotkey", this);
    connect(changeHotkeyButton, &QPushButton::clicked, this, &SettingsDialog::onChangeHotkey);

    hotkeyLayout->addWidget(hotkeyDescLabel);
    hotkeyLayout->addWidget(hotkeyLabel);
    hotkeyLayout->addWidget(changeHotkeyButton);

    // Input sources group
    auto *inputGroup = new QGroupBox("Input Sources (cycle order)", this);
    auto *inputLayout = new QVBoxLayout(inputGroup);

    inputList = new QListWidget(this);
    inputList->setSelectionMode(QAbstractItemView::SingleSelection);

    auto *buttonLayout = new QHBoxLayout();
    queryButton = new QPushButton("Query Monitor", this);
    addButton = new QPushButton("Add Input", this);
    removeButton = new QPushButton("Remove", this);
    upButton = new QPushButton("Move Up", this);
    downButton = new QPushButton("Move Down", this);

    connect(queryButton, &QPushButton::clicked, this, &SettingsDialog::onQueryMonitor);
    connect(addButton, &QPushButton::clicked, this, &SettingsDialog::onAddInput);
    connect(removeButton, &QPushButton::clicked, this, &SettingsDialog::onRemoveInput);
    connect(upButton, &QPushButton::clicked, this, &SettingsDialog::onMoveInputUp);
    connect(downButton, &QPushButton::clicked, this, &SettingsDialog::onMoveInputDown);

    buttonLayout->addWidget(queryButton);
    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addWidget(upButton);
    buttonLayout->addWidget(downButton);
    buttonLayout->addStretch();

    inputLayout->addWidget(inputList);
    inputLayout->addLayout(buttonLayout);

    // Wake display group
    auto *wakeGroup = new QGroupBox("Display Wake-up", this);
    auto *wakeLayout = new QVBoxLayout(wakeGroup);

    wakeDisplayCheckbox = new QCheckBox("Wake display when switching to this device's input", this);
    connect(wakeDisplayCheckbox, &QCheckBox::toggled, this, &SettingsDialog::onWakeDisplayToggled);

    currentInputLabel = new QLabel("This device's input:", this);
    currentInputCombo = new QComboBox(this);
    currentInputCombo->setEnabled(false);

    wakeLayout->addWidget(wakeDisplayCheckbox);
    wakeLayout->addWidget(currentInputLabel);
    wakeLayout->addWidget(currentInputCombo);

    // Dialog buttons
    auto *dialogButtonLayout = new QHBoxLayout();
    saveButton = new QPushButton("Save", this);
    cancelButton = new QPushButton("Cancel", this);

    connect(saveButton, &QPushButton::clicked, this, &SettingsDialog::saveSettings);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    dialogButtonLayout->addStretch();
    dialogButtonLayout->addWidget(saveButton);
    dialogButtonLayout->addWidget(cancelButton);

    // Add all to main layout
    mainLayout->addWidget(hotkeyGroup);
    mainLayout->addWidget(inputGroup);
    mainLayout->addWidget(wakeGroup);
    mainLayout->addLayout(dialogButtonLayout);

    // Connect input list changes to update combo
    connect(inputList->model(), &QAbstractItemModel::rowsInserted, this, &SettingsDialog::onInputListChanged);
    connect(inputList->model(), &QAbstractItemModel::rowsRemoved, this, &SettingsDialog::onInputListChanged);
    connect(inputList->model(), &QAbstractItemModel::dataChanged, this, &SettingsDialog::onInputListChanged);
}

void SettingsDialog::loadSettings() {
    // Load hotkey
    QString hotkeyStr = settings.value("hotkey", "Ctrl+Shift+M").toString();
    currentHotkey = QKeySequence(hotkeyStr);
    hotkeyLabel->setText(currentHotkey.toString());

    // Load input sources
    QStringList inputs = settings.value("inputs", QStringList() << "0x0F" << "0x11").toStringList();
    inputList->clear();
    for (const QString &input : inputs) {
        bool ok;
        quint8 value = input.toUInt(&ok, 16);
        if (ok) {
            QString displayText = QString("%1 - %2")
                .arg(input.toUpper())
                .arg(MonitorControl::getInputName(value));
            auto *item = new QListWidgetItem(displayText);
            item->setData(Qt::UserRole, input); // Store hex value as user data
            inputList->addItem(item);
        } else {
            inputList->addItem(input);
        }
    }

    // Load wake display settings
    bool wakeEnabled = settings.value("wakeDisplayEnabled", false).toBool();
    wakeDisplayCheckbox->setChecked(wakeEnabled);

    QString currentInput = settings.value("currentDeviceInput", "").toString();
    updateCurrentInputCombo();

    // Select the saved current input in combo
    int index = currentInputCombo->findData(currentInput);
    if (index >= 0) {
        currentInputCombo->setCurrentIndex(index);
    }
}

void SettingsDialog::saveSettings() {
    // Save hotkey
    settings.setValue("hotkey", currentHotkey.toString());

    // Save input sources
    QStringList inputs;
    for (int i = 0; i < inputList->count(); ++i) {
        QListWidgetItem *item = inputList->item(i);
        // Try to get the stored hex value from UserRole, fallback to text
        QString hexValue = item->data(Qt::UserRole).toString();
        if (hexValue.isEmpty()) {
            hexValue = item->text();
        }
        inputs.append(hexValue);
    }
    settings.setValue("inputs", inputs);

    // Save wake display settings
    settings.setValue("wakeDisplayEnabled", wakeDisplayCheckbox->isChecked());
    if (currentInputCombo->currentIndex() >= 0) {
        settings.setValue("currentDeviceInput", currentInputCombo->currentData().toString());
    }

    // Update monitor control with new inputs
    MonitorControl::setInputSources(inputs);

    // Emit signal so MainWindow can re-register the hotkey
    emit hotkeyChanged(currentHotkey);

    accept();
}

void SettingsDialog::onChangeHotkey() {
    if (recordingHotkey) {
        stopRecording();
        return;
    }

    recordingHotkey = true;
    changeHotkeyButton->setText("Press keys... (Esc to cancel)");
    hotkeyLabel->setText("Waiting for key combination...");
    hotkeyLabel->setStyleSheet("QLabel { background-color: #ffffcc; }");

    // Install event filter to capture keys
    installEventFilter(this);
}

void SettingsDialog::stopRecording() {
    recordingHotkey = false;
    changeHotkeyButton->setText("Change Hotkey");
    hotkeyLabel->setText(currentHotkey.toString());
    hotkeyLabel->setStyleSheet("");
    removeEventFilter(this);
}

bool SettingsDialog::eventFilter(QObject *obj, QEvent *event) {
    if (!recordingHotkey) {
        return QDialog::eventFilter(obj, event);
    }

    if (event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);

        // Escape cancels recording
        if (keyEvent->key() == Qt::Key_Escape) {
            stopRecording();
            return true;
        }

        // Ignore modifier-only keys
        if (keyEvent->key() == Qt::Key_Control ||
            keyEvent->key() == Qt::Key_Shift ||
            keyEvent->key() == Qt::Key_Alt ||
            keyEvent->key() == Qt::Key_Meta) {
            return true;
        }

        // Build key sequence from modifiers + key
        int key = keyEvent->key();
        Qt::KeyboardModifiers modifiers = keyEvent->modifiers();

        if (modifiers & Qt::ShiftModifier)
            key += Qt::SHIFT;
        if (modifiers & Qt::ControlModifier)
            key += Qt::CTRL;
        if (modifiers & Qt::AltModifier)
            key += Qt::ALT;
        if (modifiers & Qt::MetaModifier)
            key += Qt::META;

        currentHotkey = QKeySequence(key);
        hotkeyLabel->setText(currentHotkey.toString());
        stopRecording();

        return true;
    }

    return QDialog::eventFilter(obj, event);
}

void SettingsDialog::onAddInput() {
    bool ok;
    QString input = QInputDialog::getText(this, "Add Input Source",
                                          "Enter input source code (hex, e.g., 0x0F, 0x11, 0x19):",
                                          QLineEdit::Normal, "0x", &ok);
    if (ok && !input.isEmpty()) {
        bool parseOk;
        quint8 value = input.toUInt(&parseOk, 16);
        if (parseOk) {
            QString displayText = QString("%1 - %2")
                .arg(input.toUpper())
                .arg(MonitorControl::getInputName(value));
            auto *item = new QListWidgetItem(displayText);
            item->setData(Qt::UserRole, input);
            inputList->addItem(item);
        } else {
            inputList->addItem(input);
        }
    }
}

void SettingsDialog::onRemoveInput() {
    QListWidgetItem *item = inputList->currentItem();
    if (item) {
        delete item;
    }
}

void SettingsDialog::onMoveInputUp() {
    int currentRow = inputList->currentRow();
    if (currentRow > 0) {
        QListWidgetItem *item = inputList->takeItem(currentRow);
        inputList->insertItem(currentRow - 1, item);
        inputList->setCurrentRow(currentRow - 1);
    }
}

void SettingsDialog::onMoveInputDown() {
    int currentRow = inputList->currentRow();
    if (currentRow >= 0 && currentRow < inputList->count() - 1) {
        QListWidgetItem *item = inputList->takeItem(currentRow);
        inputList->insertItem(currentRow + 1, item);
        inputList->setCurrentRow(currentRow + 1);
    }
}

void SettingsDialog::onQueryMonitor() {
    QVector<MonitorInputInfo> availableInputs = MonitorControl::queryAvailableInputs(0);

    if (availableInputs.isEmpty()) {
        QMessageBox::warning(this, "Query Failed",
                             "Could not query monitor inputs. Using manual input instead.");
        onAddInput();
        return;
    }

    // Show dialog with available inputs
    QDialog queryDialog(this);
    queryDialog.setWindowTitle("Available Monitor Inputs");
    queryDialog.setMinimumWidth(350);

    auto *layout = new QVBoxLayout(&queryDialog);
    auto *label = new QLabel("Select inputs to add to the list:", &queryDialog);
    layout->addWidget(label);

    auto *listWidget = new QListWidget(&queryDialog);
    listWidget->setSelectionMode(QAbstractItemView::MultiSelection);

    for (const auto &input : availableInputs) {
        QString itemText = QString("%1 (0x%2)")
            .arg(input.name)
            .arg(input.value, 2, 16, QChar('0')).toUpper();
        auto *item = new QListWidgetItem(itemText);
        item->setData(Qt::UserRole, input.value);
        listWidget->addItem(item);
    }

    layout->addWidget(listWidget);

    auto *buttonBox = new QHBoxLayout();
    auto *addBtn = new QPushButton("Add Selected", &queryDialog);
    auto *cancelBtn = new QPushButton("Cancel", &queryDialog);

    connect(addBtn, &QPushButton::clicked, [&]() {
        for (int i = 0; i < listWidget->count(); ++i) {
            QListWidgetItem *item = listWidget->item(i);
            if (item->isSelected()) {
                quint8 value = item->data(Qt::UserRole).toUInt();
                QString hexValue = QString("0x%1").arg(value, 2, 16, QChar('0')).toUpper();

                // Add with name displayed
                QString displayText = QString("%1 - %2")
                    .arg(hexValue)
                    .arg(MonitorControl::getInputName(value));
                auto *newItem = new QListWidgetItem(displayText);
                newItem->setData(Qt::UserRole, hexValue);
                inputList->addItem(newItem);
            }
        }
        queryDialog.accept();
    });
    connect(cancelBtn, &QPushButton::clicked, &queryDialog, &QDialog::reject);

    buttonBox->addStretch();
    buttonBox->addWidget(addBtn);
    buttonBox->addWidget(cancelBtn);
    layout->addLayout(buttonBox);

    queryDialog.exec();
}

void SettingsDialog::onWakeDisplayToggled(bool checked) {
    currentInputCombo->setEnabled(checked);
    currentInputLabel->setEnabled(checked);
}

void SettingsDialog::onInputListChanged() {
    updateCurrentInputCombo();
}

void SettingsDialog::updateCurrentInputCombo() {
    // Save current selection
    QString currentSelection = currentInputCombo->currentData().toString();

    // Rebuild combo from input list
    currentInputCombo->clear();

    for (int i = 0; i < inputList->count(); ++i) {
        QListWidgetItem *item = inputList->item(i);
        QString hexValue = item->data(Qt::UserRole).toString();
        if (hexValue.isEmpty()) {
            hexValue = item->text();
        }

        bool ok;
        quint8 value = hexValue.toUInt(&ok, 16);
        QString displayText;
        if (ok) {
            displayText = QString("%1 - %2")
                .arg(hexValue.toUpper())
                .arg(MonitorControl::getInputName(value));
        } else {
            displayText = hexValue;
        }

        currentInputCombo->addItem(displayText, hexValue);
    }

    // Restore selection if possible
    int index = currentInputCombo->findData(currentSelection);
    if (index >= 0) {
        currentInputCombo->setCurrentIndex(index);
    }
}
