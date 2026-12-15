#ifndef OTWIN16_WELCOME_H
#define OTWIN16_WELCOME_H

#include "otctrl.h"

// WELCOME.H. Both WELCOME and OREGON record this Window subclass.
// The base contributes the window handle and virtual dispatch pointer.
// The background bitmap, OK handle and text header occupy the remaining
// 98 bytes. No methods or static storage for WelcomeWindow were linked.
//
// The actual Welcome screen uses WelcomeDlgProc. InitWelcomeDlg saves
// a separate WelcomeDlgInfo in DWL_USER. That record holds the bitmap
// pairs for OK, Cancel, Play and Stop along with its own background.

class WelcomeWindow : public Window {
    // The 14-byte name fits the array type recorded in both modules.
    static signed char szClassName[14];
    static int registered;
    DIBObj backDIB;
    HWND hOKButton;
    OTStaticText header;

    void EraseBackground(HDC);
    virtual long LocalWndProc(unsigned int, unsigned int, long);
    void Paint();

public:
    static void Register();
    WelcomeWindow(unsigned int, unsigned int);
    ~WelcomeWindow();
};
typedef char WelcomeWindowSize[sizeof(WelcomeWindow) == 102 ? 1 : -1];

#endif
