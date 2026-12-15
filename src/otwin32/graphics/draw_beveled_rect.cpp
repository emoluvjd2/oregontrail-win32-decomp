#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "otctrl.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// OTCTRL.CPP (Win16 10:0000).
// Draw a two-pixel border between highlights and shadows. The light
// edges run along the outer top and left and the inner bottom and right.
void RaisedPanel::Display(HDC hDC)
{
    HPEN hEdgePen;
    HPEN hShadowPen;
    HPEN hLightPen;
    HPEN hOldPen;

    if (hDC != 0) {
        hEdgePen = CreatePen(PS_SOLID, 2, PALETTEINDEX(87));
        hOldPen = SelectObject(hDC, hEdgePen);

        MoveToEx(hDC, rect.left + 1, rect.top + 1, 0);
        LineTo(hDC, rect.right - 1, rect.top + 1);
        LineTo(hDC, rect.right - 1, rect.bottom - 1);
        LineTo(hDC, rect.left + 1, rect.bottom - 1);
        LineTo(hDC, rect.left + 1, rect.top + 1);

        hShadowPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(136));
        SelectObject(hDC, hShadowPen);

        MoveToEx(hDC, rect.left + 2, rect.top + 2, 0);
        LineTo(hDC, rect.right - 2, rect.top + 2);
        MoveToEx(hDC, rect.right, rect.top, 0);
        LineTo(hDC, rect.right, rect.bottom);
        LineTo(hDC, rect.left, rect.bottom);
        MoveToEx(hDC, rect.left + 2, rect.top + 2, 0);
        LineTo(hDC, rect.left + 2, rect.bottom - 2);

        hLightPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(131));
        SelectObject(hDC, hLightPen);

        MoveToEx(hDC, rect.left, rect.top, 0);
        LineTo(hDC, rect.right, rect.top);
        MoveToEx(hDC, rect.right - 2, rect.top + 2, 0);
        LineTo(hDC, rect.right - 2, rect.bottom - 2);
        MoveToEx(hDC, rect.left + 2, rect.bottom - 2, 0);
        LineTo(hDC, rect.right - 2, rect.bottom - 2);
        MoveToEx(hDC, rect.left, rect.top, 0);
        LineTo(hDC, rect.left, rect.bottom);

        SelectObject(hDC, hOldPen);
        DeleteObject(hEdgePen);
        DeleteObject(hShadowPen);
        DeleteObject(hLightPen);
    }
}

#pragma optimize("", on)
