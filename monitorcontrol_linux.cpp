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

// Retrieve the monitor's DDC/CI capabilities string on an open, address-configured
// fd. The string is delivered in fragments via repeated "Capabilities Request"
// (0xF3) commands with an advancing offset, until an empty fragment is returned.
bool ddcReadCapabilities(int fd, QString &caps) {
    QByteArray buffer;
    int offset = 0;

    for (int iter = 0; iter < 128; iter++) { // safety cap on fragment count
        unsigned char cmd[6];
        cmd[0] = 0x51;               // Host source address
        cmd[1] = 0x83;               // Length: 0x80 | 3 data bytes
        cmd[2] = 0xF3;               // Capabilities request
        cmd[3] = (offset >> 8) & 0xFF; // Offset high
        cmd[4] = offset & 0xFF;        // Offset low

        unsigned char checksum = DDC_WRITE_XOR;
        for (int i = 0; i < 5; i++) {
            checksum ^= cmd[i];
        }
        cmd[5] = checksum;

        // A stale/mismatched reply (e.g. an in-flight poll response) is retried
        // rather than treated as end-of-string.
        int fragLen = -1;
        for (int attempt = 0; attempt < 4 && fragLen < 0; attempt++) {
            if (write(fd, cmd, 6) != 6) {
                continue;
            }
            usleep(50000); // >=40ms before reading the reply

            unsigned char r[64];
            ssize_t n = read(fd, r, sizeof(r));
            if (n < 6) {
                continue;
            }

            // Reply layout: [0]src [1]len [2]reply-op(0xE3) [3]off-hi [4]off-lo
            //               [5..]fragment [last]checksum
            int dataLen = r[1] & 0x7F;          // data bytes following the length
            int candidate = dataLen - 3;        // minus op + 2 offset bytes
            bool valid = r[2] == 0xE3 &&
                         r[3] == cmd[3] && r[4] == cmd[4] &&
                         candidate >= 0 && (5 + candidate) <= (int)n;
            if (!valid) {
                continue; // stale or malformed - retry this offset
            }

            for (int i = 0; i < candidate; i++) {
                buffer.append((char)r[5 + i]);
            }
            fragLen = candidate;
        }

        if (fragLen < 0) {
            return false;         // could not read this fragment after retries
        }
        if (fragLen == 0) {
            caps = QString::fromLatin1(buffer);
            return true;          // empty fragment marks the end
        }
        offset += fragLen;
    }

    caps = QString::fromLatin1(buffer);
    return !caps.isEmpty();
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

        // Only query a bus with a responding DDC/CI monitor.
        quint8 current;
        if (!ddcGetVcp(fd, 0x60, current)) {
            close(fd);
            continue;
        }

        QString caps;
        bool haveCaps = ddcReadCapabilities(fd, caps);
        close(fd);

        if (!haveCaps) {
            break; // monitor found but capabilities unavailable -> use defaults
        }

        qDebug() << "Monitor capabilities:" << caps;

        // Parse the capabilities string for the input-source feature, matching
        // the Windows implementation. Format: ...vcp(...60(0F 11 12 19)...)...
        int vcpStart = caps.indexOf("vcp(");
        if (vcpStart != -1) {
            int inputStart = caps.indexOf("60(", vcpStart);
            if (inputStart != -1) {
                int inputEnd = caps.indexOf(")", inputStart + 3);
                if (inputEnd != -1) {
                    QString inputValues = caps.mid(inputStart + 3, inputEnd - inputStart - 3).trimmed();
                    const QStringList values = inputValues.split(' ', Qt::SkipEmptyParts);

                    for (const QString &val : values) {
                        bool ok;
                        quint8 inputVal = val.toUInt(&ok, 16);
                        if (ok) {
                            inputs.append({inputVal, MonitorControl::getInputName(inputVal)});
                        }
                    }
                }
            }
        }

        if (!inputs.isEmpty()) {
            return inputs;
        }
        break; // parsed nothing usable -> fall through to defaults
    }

    // Return defaults if no monitor found or capabilities could not be parsed.
    if (inputs.isEmpty()) {
        qWarning() << "Could not query monitor inputs, returning defaults";
        inputs.append({0x0F, "DisplayPort-1"});
        inputs.append({0x11, "HDMI-1"});
        inputs.append({0x12, "HDMI-2"});
    }

    return inputs;
}

#endif // !Q_OS_WIN
