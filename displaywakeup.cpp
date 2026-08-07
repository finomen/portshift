#include "displaywakeup.h"
#include <QDebug>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#endif

void DisplayWakeup::wakeDisplay() {
#ifdef Q_OS_WIN
    // On Windows, simulate a key press (VK_SHIFT with KEYEVENTF_EXTENDEDKEY)
    // This will wake the display without typing anything
    INPUT input[2] = {};

    // Key down
    input[0].type = INPUT_KEYBOARD;
    input[0].ki.wVk = VK_SHIFT;
    input[0].ki.dwFlags = 0;

    // Key up
    input[1].type = INPUT_KEYBOARD;
    input[1].ki.wVk = VK_SHIFT;
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;

    SendInput(2, input, sizeof(INPUT));
    qDebug() << "Display wake-up: Simulated Shift key press";

#else
    // On Linux (X11/XWayland), mirror the Windows behaviour: fake a Shift
    // key press/release via the XTEST extension. This wakes the display
    // without typing anything and needs no external tools like xdotool.
    Display *display = XOpenDisplay(nullptr);
    if (!display) {
        qWarning() << "Display wake-up: could not open X display";
        return;
    }

    KeyCode shift = XKeysymToKeycode(display, XK_Shift_L);
    if (shift != 0) {
        XTestFakeKeyEvent(display, shift, True, 0);  // key down
        XTestFakeKeyEvent(display, shift, False, 0); // key up
        XFlush(display);
        qDebug() << "Display wake-up: Simulated Shift key press";
    } else {
        qWarning() << "Display wake-up: could not resolve Shift keycode";
    }

    XCloseDisplay(display);
#endif
}
