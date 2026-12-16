#include "travel_class.h"
#include "../app/main.h"
// Draw the trail condition marker and its color-coded label.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <string.h>

#include "usergame.h"

static inline int CenterX(long left, long right)
{
    return left + (right - left) / 2;
}

// Temperature is a level. Each step raises the column five pixels and
// selects a matching label and text color below the thermometer.
void TravelClass::DisplayTherm(HDC dc)
{
    int marker_delta;
    char condition_text[40];
    short condition;
    COLORREF old_color;
    RECT label_rect;
    HFONT old_font;
    HPEN old_pen;
    HPEN pen;

    thermDIB.Display(dc, 0, 0);

    {
        pen = CreatePen(PS_SOLID, 2, PALETTEINDEX(41));
        old_pen = static_cast<HPEN>(SelectObject(dc, pen));
        MoveToEx(
            dc,
            CenterX(thermDIB.rect.left, thermDIB.rect.right) - 1,
            thermDIB.rect.top + 45,
            0);
        // Screen coordinates increase downward. Subtract the column height
        // from the bulb position to find the upper endpoint.
        marker_delta = 45 - CUserGame::usergame->Temperature * 5;
        LineTo(
            dc,
            CenterX(thermDIB.rect.left, thermDIB.rect.right) - 1,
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

    // The old caption can be wider than the new one. Clear the margins
    // on both sides before drawing the centered replacement.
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
    // The six levels run from cold blue through purple to hot red.
    // The column keeps its own palette color.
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
        CenterX(label_rect.left, label_rect.right),
        label_rect.top,
        condition_text,
        strlen(condition_text));
    SetTextColor(dc, old_color);
    SelectObject(dc, old_font);
}
