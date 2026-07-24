#ifndef MONITORCONTROL_H
#define MONITORCONTROL_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QPair>

struct MonitorInputInfo {
    quint8 value;
    QString name;
};

class MonitorControl {
public:
    static void switchInput();
    static void setInputSources(const QStringList &sources);
    static QStringList getInputSources();
    static QVector<MonitorInputInfo> queryAvailableInputs(int monitorIndex = 0);
    static QString getInputName(quint8 inputValue);
    static quint8 getCurrentMonitorInput(int monitorIndex = 0);

private:
    static bool setMonitorInput(int monitorIndex, quint8 inputSource);
    static int getCurrentInputIndex();
    static void saveCurrentInputIndex(int index);

    static QStringList inputSources;
};

#endif // MONITORCONTROL_H
