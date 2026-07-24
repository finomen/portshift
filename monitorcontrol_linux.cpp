#include "monitorcontrol_linux.h"

#ifndef Q_OS_WIN

#include <QDebug>
#include <QDir>
#include <QStringList>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <algorithm>
#include <cstring>

namespace {

const int DDC_ADDR = 0x37; // DDC/CI slave address (7-bit)

// Checksum seed for a host->display packet is the 8-bit write address (0x37 << 1).
const unsigned char DDC_WRITE_XOR = DDC_ADDR << 1; // 0x6E

// Enumerate every /dev/i2c-* bus, sorted numerically. The DDC/CI monitor is not
// necessarily on a low-numbered bus (e.g. a Dell over DP can land on i2c-15).
QStringList i2cBuses() {
    QDir dev("/dev");
    QStringList entries = dev.entryList(QStringList() << "i2c-*", QDir::System);

    // Sort by the numeric suffix so i2c-2 comes before i2c-10.
    std::sort(entries.begin(), entries.end(), [](const QString &a, const QString &b) {
        return a.mid(4).toInt() < b.mid(4).toInt();
    });

    QStringList paths;
    for (const QString &e : entries) {
        paths << "/dev/" + e;
    }
    return paths;
}

// Perform a DDC/CI "Get VCP feature" exchange for the given VCP code on an open,
// address-configured fd. Returns true and fills currentValue on a valid response.
bool ddcGetVcp(int fd, quint8 vcpCode, quint8 &currentValue) {
    unsigned char cmd[5];
    cmd[0] = 0x51;    // Host source address
    cmd[1] = 0x82;    // Length: 0x80 | 2 data bytes
    cmd[2] = 0x01;    // GET VCP feature
    cmd[3] = vcpCode; // VCP code

    unsigned char checksum = DDC_WRITE_XOR;
    for (int i = 0; i < 4; i++) {
        checksum ^= cmd[i];
    }
    cmd[4] = checksum;

    if (write(fd, cmd, 5) != 5) {
        return false;
    }

    usleep(50000); // DDC/CI requires >=40ms before reading the reply

    unsigned char response[12];
    if (read(fd, response, sizeof(response)) != (ssize_t)sizeof(response)) {
        return false;
    }

    // DDC/CI "VCP feature reply" layout:
    //   [0]src [1]len [2]reply-op(0x02) [3]result(0x00=ok) [4]vcp-code
    //   [5]type [6]max-hi [7]max-lo [8]cur-hi [9]cur-lo [10]checksum
    if (response[2] == 0x02 && response[3] == 0x00 && response[4] == vcpCode) {
        currentValue = response[9]; // current value, low byte
        return true;
    }
    return false;
}

} // namespace

// DDC/CI communication over I2C
bool MonitorControlLinux::setMonitorInput(int monitorIndex, quint8 inputSource) {
    Q_UNUSED(monitorIndex);

    for (const QString &device : i2cBuses()) {
        int fd = open(device.toLocal8Bit().constData(), O_RDWR);
        if (fd < 0) {
            continue; // Try next device
        }

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        // Only send to a bus that actually has a DDC/CI-capable monitor. This
        // skips buses with no monitor and panels that don't speak DDC/CI (e.g.
        // the internal laptop eDP), avoiding a write to the wrong device.
        quint8 current;
        if (!ddcGetVcp(fd, 0x60, current)) {
            close(fd);
            continue;
        }

        // Build DDC/CI "Set VCP feature" command (VCP code 0x60 = input source):
        // [source][length][SET][VCP code][value high][value low][checksum]
        unsigned char cmd[7];
        cmd[0] = 0x51;        // Host source address
        cmd[1] = 0x84;        // Length: 0x80 | 4 data bytes
        cmd[2] = 0x03;        // SET VCP feature
        cmd[3] = 0x60;        // VCP code for input source
        cmd[4] = 0x00;        // Value high byte (0 for input source)
        cmd[5] = inputSource; // Value low byte (input source value)

        // Checksum XORs all bytes, seeded with the display write address (0x6E).
        unsigned char checksum = DDC_WRITE_XOR;
        for (int i = 0; i < 6; i++) {
            checksum ^= cmd[i];
        }
        cmd[6] = checksum;

        if (write(fd, cmd, 7) == 7) {
            qDebug() << "Successfully sent DDC/CI set-input command to" << device;
            close(fd);
            return true;
        }

        close(fd);
    }

    qWarning() << "Failed to communicate with monitor via I2C";
    return false;
}

quint8 MonitorControlLinux::getCurrentInput(int monitorIndex) {
    Q_UNUSED(monitorIndex);

    for (const QString &device : i2cBuses()) {
        int fd = open(device.toLocal8Bit().constData(), O_RDWR);
        if (fd < 0) continue;

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        quint8 currentValue;
        if (ddcGetVcp(fd, 0x60, currentValue)) {
            close(fd);
            qDebug() << "Current monitor input:" << Qt::hex << currentValue;
            return currentValue;
        }

        close(fd);
    }

    return 0;
}

QVector<MonitorInputInfo> MonitorControlLinux::queryAvailableInputs(int monitorIndex) {
    Q_UNUSED(monitorIndex);

    QVector<MonitorInputInfo> inputs;

    for (const QString &device : i2cBuses()) {
        int fd = open(device.toLocal8Bit().constData(), O_RDWR);
        if (fd < 0) continue;

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        // Only report inputs for a bus with a responding DDC/CI monitor.
        quint8 current;
        bool hasMonitor = ddcGetVcp(fd, 0x60, current);
        close(fd);

        if (!hasMonitor) {
            continue;
        }

        // Note: a full DDC/CI capabilities (0xF3) parse is complex; return the
        // common input sources as defaults for a detected monitor.
        inputs.append({0x0F, "DisplayPort-1"});
        inputs.append({0x11, "HDMI-1"});
        inputs.append({0x12, "HDMI-2"});
        inputs.append({0x01, "VGA-1"});
        return inputs;
    }

    // Return defaults if no monitor found
    if (inputs.isEmpty()) {
        inputs.append({0x0F, "DisplayPort-1"});
        inputs.append({0x11, "HDMI-1"});
        inputs.append({0x12, "HDMI-2"});
    }

    return inputs;
}

#endif // !Q_OS_WIN
