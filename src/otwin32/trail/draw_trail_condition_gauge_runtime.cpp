#include "travel_class.h"
#include "../app/main.h"
// Draw the trail condition marker and its color-coded label.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <string.h>
#pragma intrinsic(strlen, memset)

#include "usergame.h"

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Temperature is a level. Each step raises the column five pixels and
// selects a matching label and text color below the thermometer.
void TravelClass::DisplayTherm(HDC dc)
{
    int marker_delta;
    COLORREF old_color;
    RECT label_rect;
    HFONT old_font;
    HPEN old_pen;
    HPEN pen;
    char condition_text[40];
    short condition;

    thermDIB.Display(dc, 0, 0);

    {
        pen = CreatePen(PS_SOLID, 2, PALETTEINDEX(41));
        old_pen = static_cast<HPEN>(SelectObject(dc, pen));
        MoveToEx(
            dc,
            (thermDIB.rect.left + (thermDIB.rect.right - thermDIB.rect.left) / 2) - 1,
            thermDIB.rect.top + 45,
            0);
        marker_delta = 45 - CUserGame::usergame->Temperature * 5;
        LineTo(
            dc,
            (thermDIB.rect.left + (thermDIB.rect.right - thermDIB.rect.left) / 2) - 1,
            thermDIB.rect.top + marker_delta);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
    }

    old_font = static_cast<HFONT>(SelectObject(
        dc,
        Main::hSmallFont));
    SetBkMode(dc, TRANSPARENT);
    SetTextAlign(dc, TA_CENTER);

    memset(condition_text, 0, sizeof(condition_text));

    LoadStringA(
        static_cast<HINSTANCE>(Main::hInstance),
        0x80 + CUserGame::usergame->Temperature,
        condition_text,
        sizeof(condition_text) - 1);

    label_rect.left = thermDIB.rect.left - 15;
    label_rect.top = thermDIB.rect.bottom + 5;
    label_rect.right = thermDIB.rect.right + 15;
    label_rect.bottom = thermDIB.rect.bottom + 22;
    FillRect(
        dc,
        &label_rect,
        static_cast<HBRUSH>(Main::hBackBrush));

    condition = CUserGame::usergame->Temperature;
    old_color = GetTextColor(dc);
    if (condition == 5) {
        SetTextColor(dc, RGB(255, 0, 0));
    } else if (condition == 4) {
        SetTextColor(dc, RGB(127, 0, 0));
    } else if (condition == 3) {
        SetTextColor(dc, RGB(255, 0, 127));
    } else if (condition == 2) {
        SetTextColor(dc, RGB(127, 0, 127));
    } else if (condition == 1) {
        SetTextColor(dc, RGB(0, 0, 127));
    } else {
        SetTextColor(dc, RGB(0, 0, 255));
    }

    TextOutA(
        dc,
        (label_rect.left + (label_rect.right - label_rect.left) / 2),
        label_rect.top,
        condition_text,
        strlen(condition_text));
    SetTextColor(dc, old_color);
    SelectObject(dc, old_font);
}

#pragma optimize("", on)
#pragma code_seg()
