#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "../graphics/otctrl.h"

#pragma comment(lib, "kernel32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// OTCTRL.CPP (Win16 10:0276).
// Convert the panel resource's origin and dimensions into the four
// edges used to draw its border.
int RaisedPanel::LoadRes(HINSTANCE hInstance, LPCSTR resID)
{
    HGLOBAL hGlobal;
    const RaisedPanelRes* panRes;

    if (resID == 0) {
        return 0;
    }

    hGlobal = LoadResource(
        hInstance,
        FindResourceA(hInstance, resID, MAKEINTRESOURCE(RT_RAISEDPANEL)));
    if (hGlobal == 0) {
        return 0;
    }

    panRes = static_cast<const RaisedPanelRes*>(LockResource(hGlobal));
    rect.left = panRes->x;
    rect.top = panRes->y;
    rect.right = panRes->width + panRes->x;
    rect.bottom = panRes->height + panRes->y;
    FreeResource(hGlobal);
    return 1;
}

#pragma optimize("", on)
