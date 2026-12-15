#define WIN32_LEAN_AND_MEAN
#include "travel_class.h"
#include "../app/main.h"

// Trail status and travel conditions at 0x0042d5d0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <string.h>
#include <stdlib.h>
#include "usergame.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#pragma pack(push, 1)

#include "landmark.h"

#pragma pack(pop)

static inline void DisplayTravelStatus(HWND dialog, const char* text)
{
    SetWindowTextA(GetDlgItem(dialog, 0x107b), text);
}

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma intrinsic(strcmp)
#pragma intrinsic(strcpy)
#pragma intrinsic(strcat)
#pragma intrinsic(memset)

#define OTWIN_CLEAR_STATUS_TEXT_0042d5d0() \
    memset(desired_text, 0, sizeof(desired_text))

#define OTWIN_REFRESH_STATUS_TEXT_0042d5d0(control_id, desired_value) \
    GetWindowTextA( \
        GetDlgItem(owner, control_id), \
        current_text, \
        0x27); \
    if (strcmp(current_text, desired_value) != 0) { \
        SetWindowTextA( \
            GetDlgItem(owner, control_id), \
            desired_value); \
    }

// Update the date, mileage and supplies only when their text changes.
// Repaint the thermometer and weather on every refresh.
void TravelClass::UpdateConditions(
    HWND owner)
{
    char desired_text[40];
    char current_text[40];
    int miles;
    HDC dc;

    strncpy(
        desired_text,
        CUserGame::usergame->SimTime.DateString,
        0x27);
    GetWindowTextA(
        GetDlgItem(owner, 0x1069),
        current_text,
        0x27);
    if (strcmp(desired_text, current_text) != 0) {
        SetWindowTextA(
            GetDlgItem(owner, 0x1069),
            CUserGame::usergame->SimTime.DateString);
    }

    dc = GetDC(owner);
    SelectPalette(dc, Main::hPal, 0);
    RealizePalette(dc);
    DisplayTherm(dc);
    DisplayWeather(dc);
    ReleaseDC(owner, dc);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    strcpy(desired_text, "To ");
    LoadStringA(
        Main::hSuppInst,
        CLandmark::landmark->GetShortName(),
        desired_text + 3,
        0x23);
    strcat(desired_text, ":");
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x106c, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    // Clamp only the displayed distance when a move passes the landmark.
    miles = CUserGame::usergame->MilesToNext;
    if (miles < 0) {
        miles = 0;
    }
    _itoa(miles, desired_text, 10);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x106d, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    _itoa(
        CUserGame::usergame->TotalMiles,
        desired_text,
        10);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x106f, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    _itoa(
        CUserGame::usergame->Food +
            CUserGame::usergame->PerishableFood,
        desired_text,
        10);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x1071, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    // Every 35 points of group health select the next description.
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->GroupHealth / 35 + 0xb0,
        desired_text,
        0x27);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x1073, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->Rations + 0x50,
        desired_text,
        0x27);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x1075, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->Pace + 0x60,
        desired_text,
        0x27);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x1077, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->GetWagonWeightStr(),
        desired_text,
        0x27);
    OTWIN_REFRESH_STATUS_TEXT_0042d5d0(0x1079, desired_text);

    OTWIN_CLEAR_STATUS_TEXT_0042d5d0();
    // The first matching state supplies the caption. Stopping overrides every
    // wagon condition, and camping takes precedence over waiting at a river.
    if (this->simState == simstopped) {
        goto simState;
    }
    if ((CUserGame::usergame->WagonCondition & 0x10) != 0) {
        DisplayTravelStatus(owner, "Resting");
    } else if ((CUserGame::usergame->WagonCondition & 0x20) != 0) {
        DisplayTravelStatus(owner, "Delayed");
    } else if (travelTics >= travelTicsPerDay) {
        DisplayTravelStatus(owner, "Camping");
    } else if ((CUserGame::usergame->WagonCondition & 0x40) != 0) {
        DisplayTravelStatus(owner, "Waiting");
    } else if (this->wagonState == wagonmoving) {
        DisplayTravelStatus(owner, "Moving");
    } else {
        DisplayTravelStatus(owner, "River-crossing");
    }
    goto refresh;
simState:
    DisplayTravelStatus(owner, "Stopped");
refresh:
    // The separate party status dialog handles 0x47e as kRefreshStatus.
    if (IsWindow(Main::hNonModalChild2) != 0) {
        PostMessageA(Main::hNonModalChild2, 0x47e, 0, 0);
    }
}

#undef OTWIN_REFRESH_STATUS_TEXT_0042d5d0
#undef OTWIN_CLEAR_STATUS_TEXT_0042d5d0

#pragma optimize("", on)
#pragma code_seg()
