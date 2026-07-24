#include "monitorcontrol.h"
#include "displaywakeup.h"
#include <QSettings>
#include <QDebug>

#ifdef Q_OS_WIN
#include "monitorcontrol_win.h"
#else
#include "monitorcontrol_linux.h"
#endif

QStringList MonitorControl::inputSources;

void MonitorControl::switchInput() {
    if (inputSources.isEmpty()) {
        QSettings settings("PortShift", "PortShift");
        inputSources = settings.value("inputs", QStringList() << "0x0F" << "0x11").toStringList();
    }

    if (inputSources.isEmpty()) {
        qWarning() << "No input sources configured";
        return;
    }

    int currentIndex = getCurrentInputIndex();
    int nextIndex = (currentIndex + 1) % inputSources.size();

    bool ok;
    quint8 inputCode = inputSources[nextIndex].toUInt(&ok, 16);

    if (!ok) {
        qWarning() << "Invalid input code:" << inputSources[nextIndex];
        return;
    }

    if (setMonitorInput(0, inputCode)) {
        saveCurrentInputIndex(nextIndex);
        qDebug() << "Switched to input:" << inputSources[nextIndex];
    } else {
        qWarning() << "Failed to switch input";
    }
}

void MonitorControl::setInputSources(const QStringList &sources) {
    inputSources = sources;
}

QStringList MonitorControl::getInputSources() {
    return inputSources;
}

int MonitorControl::getCurrentInputIndex() {
    QSettings settings("PortShift", "PortShift");
    return settings.value("currentInputIndex", 0).toInt();
}

void MonitorControl::saveCurrentInputIndex(int index) {
    QSettings settings("PortShift", "PortShift");
    settings.setValue("currentInputIndex", index);
}

QVector<MonitorInputInfo> MonitorControl::queryAvailableInputs(int monitorIndex) {
#ifdef Q_OS_WIN
    return MonitorControlWin::queryAvailableInputs(monitorIndex);
#else
    return MonitorControlLinux::queryAvailableInputs(monitorIndex);
#endif
}

QString MonitorControl::getInputName(quint8 inputValue) {
    switch (inputValue) {
        case 0x01: return "VGA-1";
        case 0x03: return "DVI-1";
        case 0x04: return "DVI-2";
        case 0x0F: return "DisplayPort-1";
        case 0x10: return "DisplayPort-2";
        case 0x11: return "HDMI-1";
        case 0x12: return "HDMI-2";
        case 0x19: return "Thunderbolt";
        case 0x1B: return "USB-C";
        default: return QString("Input 0x%1").arg(inputValue, 2, 16, QChar('0')).toUpper();
    }
}

quint8 MonitorControl::getCurrentMonitorInput(int monitorIndex) {
#ifdef Q_OS_WIN
    return MonitorControlWin::getCurrentInput(monitorIndex);
#else
    return MonitorControlLinux::getCurrentInput(monitorIndex);
#endif
}

bool MonitorControl::setMonitorInput(int monitorIndex, quint8 inputSource) {
#ifdef Q_OS_WIN
    return MonitorControlWin::setMonitorInput(monitorIndex, inputSource);
#else
    return MonitorControlLinux::setMonitorInput(monitorIndex, inputSource);
#endif
}
