#ifndef MONITORCONTROL_WIN_H
#define MONITORCONTROL_WIN_H

#include <QtGlobal>
#include <QVector>
#include "monitorcontrol.h"

#ifdef Q_OS_WIN

class MonitorControlWin {
public:
    static bool setMonitorInput(int monitorIndex, quint8 inputSource);
    static QVector<MonitorInputInfo> queryAvailableInputs(int monitorIndex);
};

#endif // Q_OS_WIN

#endif // MONITORCONTROL_WIN_H
