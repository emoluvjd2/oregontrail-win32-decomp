#define WINVER 0x030a
#include "../app/main.h"
#include "travel_class.h"
#include <string.h>
#pragma intrinsic(strlen, memset)

#include "usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// The weather code selects both the picture and its caption.
// Center the caption under the picture, clear of the thermometer.
void TravelClass::DisplayWeather(HDC hDC)
{
    RECT rect;
    int oldAlign;
    char text[40];

    weatherDIBs[CUserGame::usergame->GetWeather()].Display(hDC);

    rect.left = conditionsPanel.rect.left + 3;
    rect.right = thermDIB.rect.left - 15;
    rect.top = weatherDIBs[0].rect.bottom + 5;
    rect.bottom = rect.top + 22;
    FillRect(
        hDC,
        &rect,
        Main::hBackBrush);

    SetBkMode(hDC, TRANSPARENT);
    SetTextColor(hDC, 0);
    HFONT hOldFont = SelectObject(
        hDC,
        Main::hSmallFont);
    oldAlign = SetTextAlign(hDC, TA_CENTER);

    memset(text, 0, sizeof text);

    LoadStringA(
        Main::hInstance,
        112 + CUserGame::usergame->GetWeather(),
        text,
        sizeof(text) - 1);

    TextOutA(
        hDC,
        weatherDIBs[0].rect.left + ((weatherDIBs[0].rect.right - weatherDIBs[0].rect.left) / 2),
        weatherDIBs[0].rect.bottom + 5,
        text,
        strlen(text));

    SetTextAlign(hDC, oldAlign);
    SelectObject(hDC, hOldFont);
}

#pragma optimize("", on)
