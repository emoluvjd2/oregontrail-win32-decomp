#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "../app/gendlg.h"
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <string.h>
#include "trail_journal_state.h"

#pragma intrinsic(memset, strcpy, strcat)

int __stdcall ChangeRationsDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

#pragma optimize("s", off)
#pragma optimize("t", on)

void TravelClass::DoRations(HWND owner_window)
{
    int old_rations = CUserGame::usergame->Rations;
    // The original action reads a short even though the modal dialog writes an int.
    short selected_rations;
    char ration_text[25];
    char diary_message[100];

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChangeRationsDlgProc,
        MAKEINTRESOURCE(0xf3),
        (LPARAM)&selected_rations);

    if (-1 < selected_rations) {
        ChangeRations(
            owner_window,
            CUserGame::usergame->Rations,
            selected_rations);
        CUserGame::usergame->Rations = selected_rations;
    }

    if (CUserGame::usergame->Rations != old_rations) {
        memset(diary_message, 0, sizeof(diary_message));
        memset(ration_text, 0, sizeof(ration_text));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(diary_message, OT_TEXT_PARTY_RATIONS);
        } else {
            strcpy(diary_message, OT_TEXT_SOLO_RATIONS);
        }

        LoadStringA(
            Main::hInstance,
            static_cast<unsigned int>(CUserGame::usergame->Rations + 0x50),
            ration_text,
            0x18);
        _strlwr(ration_text);
        strcat(diary_message, ration_text);
        strcat(diary_message, " portions.");

        trailLog->AddEntry(diary_message);
    }

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay->PlayTune(owner_window);
    }
}

#pragma comment(lib, "user32.lib")

#pragma optimize("", on)
