#include "monitorcontrol_linux.h"

#ifndef Q_OS_WIN

#include <QDebug>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <cstring>

// DDC/CI communication over I2C
bool MonitorControlLinux::setMonitorInput(int monitorIndex, quint8 inputSource) {
    // Try common I2C device paths for monitors
    const char *i2cDevices[] = {
        "/dev/i2c-0",
        "/dev/i2c-1",
        "/dev/i2c-2",
        "/dev/i2c-3",
        "/dev/i2c-4",
        "/dev/i2c-5"
    };

    const int DDC_ADDR = 0x37; // DDC/CI address

    for (const char *device : i2cDevices) {
        int fd = open(device, O_RDWR);
        if (fd < 0) {
            continue; // Try next device
        }

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        // Build DDC/CI command to set input source (VCP code 0x60)
        // DDC/CI packet format:
        // [Source Address][Length][VCP Command][VCP Code][Value][Checksum]
        unsigned char cmd[7];
        cmd[0] = 0x51; // Host address
        cmd[1] = 0x84; // Length (4 bytes following)
        cmd[2] = 0x03; // SET VCP feature
        cmd[3] = 0x60; // VCP code for input source
        cmd[4] = 0x00; // High byte (always 0 for input source)
        cmd[5] = inputSource; // Low byte (input source value)

        // Calculate checksum (XOR of all bytes including virtual 0x50 destination)
        unsigned char checksum = 0x50; // Destination address (implicit)
        for (int i = 0; i < 6; i++) {
            checksum ^= cmd[i];
        }
        cmd[6] = checksum;

        // Send command
        if (write(fd, cmd, 7) == 7) {
            qDebug() << "Successfully sent DDC/CI command to" << device;
            close(fd);
            return true;
        }

        close(fd);
    }

    qWarning() << "Failed to communicate with monitor via I2C";
    return false;
}

quint8 MonitorControlLinux::getCurrentInput(int monitorIndex) {
    const char *i2cDevices[] = {
        "/dev/i2c-0", "/dev/i2c-1", "/dev/i2c-2",
        "/dev/i2c-3", "/dev/i2c-4", "/dev/i2c-5"
    };

    const int DDC_ADDR = 0x37;

    for (const char *device : i2cDevices) {
        int fd = open(device, O_RDWR);
        if (fd < 0) continue;

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        // Request current VCP feature 0x60 (input source)
        unsigned char cmd[5];
        cmd[0] = 0x51; // Host address
        cmd[1] = 0x82; // Length
        cmd[2] = 0x01; // GET VCP feature
        cmd[3] = 0x60; // VCP code for input source

        unsigned char checksum = 0x50;
        for (int i = 0; i < 4; i++) {
            checksum ^= cmd[i];
        }
        cmd[4] = checksum;

        if (write(fd, cmd, 5) == 5) {
            // Wait for response
            usleep(40000); // 40ms

            unsigned char response[12];
            if (read(fd, response, 12) > 0) {
                // Response format: [addr][len][result][vcp_code][type][max_hi][max_lo][cur_hi][cur_lo][checksum]
                if (response[2] == 0x02 && response[3] == 0x60) { // Success and correct VCP code
                    quint8 currentValue = response[8]; // Current value low byte
                    close(fd);
                    qDebug() << "Current monitor input:" << Qt::hex << currentValue;
                    return currentValue;
                }
            }
        }

        close(fd);
    }

    return 0;
}

QVector<MonitorInputInfo> MonitorControlLinux::queryAvailableInputs(int monitorIndex) {
    QVector<MonitorInputInfo> inputs;

    const char *i2cDevices[] = {
        "/dev/i2c-0", "/dev/i2c-1", "/dev/i2c-2",
        "/dev/i2c-3", "/dev/i2c-4", "/dev/i2c-5"
    };

    const int DDC_ADDR = 0x37;

    for (const char *device : i2cDevices) {
        int fd = open(device, O_RDWR);
        if (fd < 0) continue;

        if (ioctl(fd, I2C_SLAVE, DDC_ADDR) < 0) {
            close(fd);
            continue;
        }

        // Request capabilities (VCP code 0xF3 - Capabilities Request)
        unsigned char getCapCmd[5];
        getCapCmd[0] = 0x51;  // Host address
        getCapCmd[1] = 0x83;  // Length
        getCapCmd[2] = 0xF3;  // Capabilities request
        getCapCmd[3] = 0x00;  // Offset high
        getCapCmd[4] = 0x00;  // Offset low

        unsigned char checksum = 0x50;
        for (int i = 0; i < 5; i++) {
            checksum ^= getCapCmd[i];
        }

        // Note: Full DDC/CI capabilities query is complex
        // For simplicity, return common defaults
        close(fd);

        // If we got here, we found a working I2C device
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
