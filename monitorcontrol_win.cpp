#include "monitorcontrol_win.h"

#ifdef Q_OS_WIN

#include <windows.h>
#include <physicalmonitorenumerationapi.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <QDebug>

#pragma comment(lib, "Dxva2.lib")

struct MonitorEnumData {
    int counter;
    HMONITOR monitor;
};

bool MonitorControlWin::setMonitorInput(int monitorIndex, quint8 inputSource) {
    MonitorEnumData enumData = { monitorIndex, nullptr };

    // Enumerate monitors to find the one at the specified index
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR hMon, HDC, LPRECT, LPARAM lParam) -> BOOL {
        auto *data = reinterpret_cast<MonitorEnumData*>(lParam);
        if (data->counter == 0) {
            data->monitor = hMon;
            return FALSE; // Stop enumeration
        }
        data->counter--;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&enumData));

    HMONITOR hMonitor = enumData.monitor;

    if (!hMonitor) {
        qWarning() << "Monitor not found at index:" << monitorIndex;
        return false;
    }

    DWORD numPhysicalMonitors;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(hMonitor, &numPhysicalMonitors)) {
        qWarning() << "Failed to get number of physical monitors";
        return false;
    }

    auto *physicalMonitors = new PHYSICAL_MONITOR[numPhysicalMonitors];
    if (!GetPhysicalMonitorsFromHMONITOR(hMonitor, numPhysicalMonitors, physicalMonitors)) {
        qWarning() << "Failed to get physical monitors";
        delete[] physicalMonitors;
        return false;
    }

    // Use DDC/CI to set input source (VCP code 0x60)
    // Note: SetVCPFeature doesn't exist in all Windows versions, use low-level API
    bool success = false;
    for (DWORD i = 0; i < numPhysicalMonitors; i++) {
        // Use the low-level function with proper signature
        DWORD currentValue = 0;
        DWORD maxValue = 0;

        // Try to set the VCP feature
        BOOL result = SetVCPFeature(physicalMonitors[i].hPhysicalMonitor, 0x60, inputSource);
        if (result) {
            success = true;
            qDebug() << "Successfully set input source to" << Qt::hex << inputSource;
        } else {
            DWORD error = GetLastError();
            qWarning() << "Failed to set VCP feature. Error code:" << error;
        }
    }

    // Clean up
    DestroyPhysicalMonitors(numPhysicalMonitors, physicalMonitors);
    delete[] physicalMonitors;

    return success;
}

quint8 MonitorControlWin::getCurrentInput(int monitorIndex) {
    MonitorEnumData enumData = { monitorIndex, nullptr };

    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR hMon, HDC, LPRECT, LPARAM lParam) -> BOOL {
        auto *data = reinterpret_cast<MonitorEnumData*>(lParam);
        if (data->counter == 0) {
            data->monitor = hMon;
            return FALSE;
        }
        data->counter--;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&enumData));

    HMONITOR hMonitor = enumData.monitor;
    if (!hMonitor) {
        return 0;
    }

    DWORD numPhysicalMonitors;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(hMonitor, &numPhysicalMonitors)) {
        return 0;
    }

    auto *physicalMonitors = new PHYSICAL_MONITOR[numPhysicalMonitors];
    if (!GetPhysicalMonitorsFromHMONITOR(hMonitor, numPhysicalMonitors, physicalMonitors)) {
        delete[] physicalMonitors;
        return 0;
    }

    quint8 currentInput = 0;
    if (numPhysicalMonitors > 0) {
        DWORD currentValue = 0;
        DWORD maxValue = 0;

        // Get VCP feature 0x60 (input source)
        if (GetVCPFeatureAndVCPFeatureReply(physicalMonitors[0].hPhysicalMonitor, 0x60, nullptr, &currentValue, &maxValue)) {
            currentInput = static_cast<quint8>(currentValue);
            qDebug() << "Current monitor input:" << Qt::hex << currentInput;
        }
    }

    DestroyPhysicalMonitors(numPhysicalMonitors, physicalMonitors);
    delete[] physicalMonitors;

    return currentInput;
}

QVector<MonitorInputInfo> MonitorControlWin::queryAvailableInputs(int monitorIndex) {
    QVector<MonitorInputInfo> inputs;

    MonitorEnumData enumData = { monitorIndex, nullptr };

    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR hMon, HDC, LPRECT, LPARAM lParam) -> BOOL {
        auto *data = reinterpret_cast<MonitorEnumData*>(lParam);
        if (data->counter == 0) {
            data->monitor = hMon;
            return FALSE;
        }
        data->counter--;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&enumData));

    HMONITOR hMonitor = enumData.monitor;
    if (!hMonitor) {
        qWarning() << "Monitor not found at index:" << monitorIndex;
        return inputs;
    }

    DWORD numPhysicalMonitors;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(hMonitor, &numPhysicalMonitors)) {
        return inputs;
    }

    auto *physicalMonitors = new PHYSICAL_MONITOR[numPhysicalMonitors];
    if (!GetPhysicalMonitorsFromHMONITOR(hMonitor, numPhysicalMonitors, physicalMonitors)) {
        delete[] physicalMonitors;
        return inputs;
    }

    // Query capabilities string from monitor
    if (numPhysicalMonitors > 0) {
        DWORD capabilitiesStringLength = 0;

        // Get required buffer size
        if (GetCapabilitiesStringLength(physicalMonitors[0].hPhysicalMonitor, &capabilitiesStringLength)) {
            auto *capabilitiesString = new char[capabilitiesStringLength];

            if (CapabilitiesRequestAndCapabilitiesReply(physicalMonitors[0].hPhysicalMonitor,
                                                         capabilitiesString,
                                                         capabilitiesStringLength)) {
                QString caps(capabilitiesString);
                qDebug() << "Monitor capabilities:" << caps;

                // Parse capabilities string to find input sources
                // Format: vcp(60(0F 11 12))  - means inputs 0x0F, 0x11, 0x12 are available
                int vcpStart = caps.indexOf("vcp(");
                if (vcpStart != -1) {
                    int inputStart = caps.indexOf("60(", vcpStart);
                    if (inputStart != -1) {
                        int inputEnd = caps.indexOf(")", inputStart + 3);
                        if (inputEnd != -1) {
                            QString inputValues = caps.mid(inputStart + 3, inputEnd - inputStart - 3).trimmed();
                            QStringList values = inputValues.split(' ', Qt::SkipEmptyParts);

                            for (const QString &val : values) {
                                bool ok;
                                quint8 inputVal = val.toUInt(&ok, 16);
                                if (ok) {
                                    MonitorInputInfo info;
                                    info.value = inputVal;

                                    // Map common input values to names
                                    switch (inputVal) {
                                        case 0x01: info.name = "VGA-1"; break;
                                        case 0x03: info.name = "DVI-1"; break;
                                        case 0x04: info.name = "DVI-2"; break;
                                        case 0x0F: info.name = "DisplayPort-1"; break;
                                        case 0x10: info.name = "DisplayPort-2"; break;
                                        case 0x11: info.name = "HDMI-1"; break;
                                        case 0x12: info.name = "HDMI-2"; break;
                                        case 0x19: info.name = "Thunderbolt"; break;
                                        case 0x1B: info.name = "USB-C"; break;
                                        default: info.name = QString("Input 0x%1").arg(inputVal, 2, 16, QChar('0')).toUpper(); break;
                                    }

                                    inputs.append(info);
                                }
                            }
                        }
                    }
                }
            }
            delete[] capabilitiesString;
        }
    }

    DestroyPhysicalMonitors(numPhysicalMonitors, physicalMonitors);
    delete[] physicalMonitors;

    // If we couldn't get capabilities, return common defaults
    if (inputs.isEmpty()) {
        qWarning() << "Could not query monitor inputs, returning defaults";
        inputs.append({0x0F, "DisplayPort-1"});
        inputs.append({0x11, "HDMI-1"});
        inputs.append({0x12, "HDMI-2"});
    }

    return inputs;
}

#endif // Q_OS_WIN
