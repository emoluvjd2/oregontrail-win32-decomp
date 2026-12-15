#ifndef OTWIN_OTCTRL_H
#define OTWIN_OTCTRL_H

#include <windows.h>
#include "positioned_bitmap_descriptor_state.h"

// OTCTRL.CPP. Panels use the Win32 RECT for painting.
#pragma pack(push, 1)
struct RaisedPanel {
    RECT rect;

    RaisedPanel();
    int LoadRes(HINSTANCE hInstance, LPCSTR resID);
    void Display(HDC hDC);
};
#pragma pack(pop)

typedef char RaisedPanelSizeCheck[
    sizeof(RaisedPanel) == 16 ? 1 : -1];

#endif
