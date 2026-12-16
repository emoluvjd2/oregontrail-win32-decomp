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

#pragma pack(push, 1)

#include "landmark.h"

#pragma pack(pop)

static inline void DisplayTravelStatus(HWND dialog, const char* text)
{
    SetWindowTextA(GetDlgItem(dialog, ID_WAGON_STATE), text);
}

#define CLEAR_STATUS_TEXT() \
    memset(desired_text, 0, sizeof(desired_text))

#define REFRESH_STATUS_TEXT(control_id, desired_value) \
    GetWindowTextA( \
        GetDlgItem(owner, control_id), \
        current_text, \
        sizeof(current_text) - 1); \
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
        sizeof(desired_text) - 1);
    GetWindowTextA(
        GetDlgItem(owner, ID_DATE),
        current_text,
        sizeof(current_text) - 1);
    if (strcmp(desired_text, current_text) != 0) {
        SetWindowTextA(
            GetDlgItem(owner, ID_DATE),
            CUserGame::usergame->SimTime.DateString);
    }

    dc = GetDC(owner);
    SelectPalette(dc, Main::hPal, 0);
    RealizePalette(dc);
    DisplayTherm(dc);
    DisplayWeather(dc);
    ReleaseDC(owner, dc);

    CLEAR_STATUS_TEXT();
    strcpy(desired_text, "To ");
    LoadStringA(
        Main::hSuppInst,
        CLandmark::landmark->GetShortName(),
        desired_text + 3,
        sizeof(desired_text) - 5);
    strcat(desired_text, ":");
    REFRESH_STATUS_TEXT(ID_DESTINATION, desired_text);

    CLEAR_STATUS_TEXT();
    // Clamp only the displayed distance when a move passes the landmark.
    miles = CUserGame::usergame->MilesToNext;
    if (miles < 0) {
        miles = 0;
    }
    _itoa(miles, desired_text, 10);
    REFRESH_STATUS_TEXT(ID_MILES_TO_GO, desired_text);

    CLEAR_STATUS_TEXT();
    _itoa(
        CUserGame::usergame->TotalMiles,
        desired_text,
        10);
    REFRESH_STATUS_TEXT(ID_MILES_TRAVELED, desired_text);

    CLEAR_STATUS_TEXT();
    _itoa(
        CUserGame::usergame->Food +
            CUserGame::usergame->PerishableFood,
        desired_text,
        10);
    REFRESH_STATUS_TEXT(ID_FOOD, desired_text);

    CLEAR_STATUS_TEXT();
    // Every 35 points of group health select the next description.
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->GroupHealth / 35 + 0xb0,
        desired_text,
        sizeof(desired_text) - 1);
    REFRESH_STATUS_TEXT(ID_HEALTH, desired_text);

    CLEAR_STATUS_TEXT();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->Rations + 0x50,
        desired_text,
        sizeof(desired_text) - 1);
    REFRESH_STATUS_TEXT(ID_RATIONS, desired_text);

    CLEAR_STATUS_TEXT();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->Pace + 0x60,
        desired_text,
        sizeof(desired_text) - 1);
    REFRESH_STATUS_TEXT(ID_PACE, desired_text);

    CLEAR_STATUS_TEXT();
    LoadStringA(
        Main::hInstance,
        CUserGame::usergame->GetWagonWeightStr(),
        desired_text,
        sizeof(desired_text) - 1);
    REFRESH_STATUS_TEXT(ID_WEIGHT, desired_text);

    CLEAR_STATUS_TEXT();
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

#undef REFRESH_STATUS_TEXT
#undef CLEAR_STATUS_TEXT
