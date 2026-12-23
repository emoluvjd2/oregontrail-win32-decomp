#ifndef OTWIN_OTCTRL_H
#define OTWIN_OTCTRL_H

#include <windows.h>
#include "positioned_bitmap_descriptor_state.h"

// OTCTRL.CPP. Panels use the Win32 RECT for painting.
struct RaisedPanel {
    enum { kPanelBorder = 2 };

    RECT rect;

    RaisedPanel();
    int LoadRes(HINSTANCE hInstance, LPCSTR resID);
    void Display(HDC hDC);
};

#endif
