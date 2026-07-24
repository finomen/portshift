#ifndef MONITORCONTROL_LINUX_H
#define MONITORCONTROL_LINUX_H

#include <QtGlobal>
#include <QVector>
#include "monitorcontrol.h"

#ifndef Q_OS_WIN

class MonitorControlLinux {
public:
    static bool setMonitorInput(int monitorIndex, quint8 inputSource);
    static quint8 getCurrentInput(int monitorIndex);
    static QVector<MonitorInputInfo> queryAvailableInputs(int monitorIndex);
};

#endif // !Q_OS_WIN

#endif // MONITORCONTROL_LINUX_H
