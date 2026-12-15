#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "../audio/playback.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <string.h>
#include "trail_journal_state.h"

#pragma intrinsic(memset, strcpy, strcat)

int ShowModalDialog(void* hInstance, HWND hDlg, void* dlgProc, const char* dlgTemplate, long lParam);

int __stdcall ChangePaceDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

#pragma optimize("s", off)
#pragma optimize("t", on)

void TravelClass::DoPace(HWND owner_window)
{
    short old_pace = CUserGame::usergame->Pace;
    // The original action reads a short even though the modal dialog writes an int.
    short selected_pace;
    char pace_text[25];
    char diary_message[100];

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChangePaceDlgProc,
        MAKEINTRESOURCE(0xf4),
        (LPARAM)&selected_pace);

    if (-1 < selected_pace) {
        ChangePace(
            owner_window,
            CUserGame::usergame->Pace,
            selected_pace);
        CUserGame::usergame->Pace = selected_pace;
    }

    if (CUserGame::usergame->Pace != old_pace) {
        memset(diary_message, 0, sizeof(diary_message));
        memset(pace_text, 0, sizeof(pace_text));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(diary_message, OT_TEXT_PARTY_PACE);
        } else {
            strcpy(diary_message, OT_TEXT_SOLO_PACE);
        }

        LoadStringA(
            Main::hInstance,
            static_cast<unsigned int>(CUserGame::usergame->Pace + 0x60),
            pace_text,
            0x18);
        _strlwr(pace_text);
        strcat(pace_text, " pace.");

        if (CUserGame::usergame->Pace != 0) {
            if (old_pace < CUserGame::usergame->Pace) {
                strcat(diary_message, "more ");
            } else {
                strcat(diary_message, "less ");
            }
        }

        strcat(diary_message, pace_text);
        trailLog->AddEntry(diary_message);

        if (Main::cdROMversion != 0) {
            if (Main::musicOn == 0) {
                return;
            }

            CloseMidi();
            SetTunes(owner_window);
        }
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
