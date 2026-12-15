// TRAVEL.CPP. Travel commands and dialog transitions.
#include "travel.h"
#include "../audio/playback_state.h"
#include "../audio/playback.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "landmark.h"
#include "../app/main.h"
#include "../app/gendlg.h"

#include "trail_journal_state.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "usermsg.h"

int __stdcall GuideDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
int __stdcall PartyStatusDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
int __stdcall TalkDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
long __stdcall TradeDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
long __stdcall ChooseRouteDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

#include "../app/application_messages.h"
#pragma optimize("s", off)
#pragma optimize("t", on)

// 0042d400
//
// Pauses trail travel, updates action controls, stops active audio playback,
// and refreshes the trail view after the pause transition.
void TravelClass::Stop(HWND owner_window)
{
    HWND owner = owner_window;

    if (simState != simstopped) {
        simState = simstopped;
        SetButtons(owner, 1);

        if (SoundState::midi_playing != 0) {
            StopMidi();
        }

        if (Main::cdROMversion != 0) {
            CloseMCI();
        } else if (SoundState::midi_playing != 0) {
            CloseMidi();
        }

        UpdateConditions(owner);
    }
}

// 0042b370
//
// Opens the guidebook dialog and resumes route audio when travel is still
// active behind the modal dialog.
void TravelClass::DoGuideBook(
    HWND owner_window,
    long guide_page)
{
    HWND owner = owner_window;

    ShowModalDialog(
        Main::hSuppInst,
        owner,
        (void*)GuideDlgProc,
        MAKEINTRESOURCE(0xfa),
        guide_page);

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay
            ->PlayTune(owner);
    }
}

// 0042b980
//
// Opens the status dialog, recreating the cached status dialog window handle
// if the previous one is invalid.
void TravelClass::DoStatus(HWND owner_window)
{
    HWND owner = owner_window;

    if (IsBadCodePtr((FARPROC)lpStatusDlgProc) != 0) {
        lpStatusDlgProc = (DLGPROC)PartyStatusDlgProc;
    }

    CreateDialogParamA(
        Main::hInstance,
        MAKEINTRESOURCE(0xf1),
        owner,
        lpStatusDlgProc,
        0);

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay
            ->PlayTune(owner);
    }
}

// 0042b9f0
//
// Opens one of the cycling talk/info dialogs and advances the cycling index.
void TravelClass::DoTalk(HWND owner_window)
{
    HWND owner = owner_window;

    ShowModalDialog(
        Main::hSuppInst,
        owner,
        (void*)TalkDlgProc,
        MAKEINTRESOURCE(0xf5),
        curTalker);

    curTalker = (curTalker + 1) % 3;

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay
            ->PlayTune(owner);
    }

}

// 0042ba70
//
// Runs the trade-selection dialog and refreshes trail state if a trade was
// accepted.
void TravelClass::DoTrade(HWND owner_window)
{
    int accepted;
    HWND owner = owner_window;

    ShowModalDialog(
        Main::hInstance,
        owner,
        (void*)TradeDlgProc,
        MAKEINTRESOURCE(0xfc),
        (long)&accepted);

    if (accepted != 0) {
        trailLog
            ->AddEntry(
                CUserMessage::usermessage.GetFinishedMessage(1));
        UpdateConditions(owner);
    }

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay
            ->PlayTune(owner);
    }
}

// 0042c110
//
// Opens the route-divide choice dialog. The current route index selects which
// dialog template and default branch value are shown to the player.
int TravelClass::GetRoute(HWND owner_window)
{
    int route_choice;
    LPCSTR template_id;
    short route_id = CLandmark::landmark->alt_nextlandmark;

    if (route_id == 9) {
        route_choice = 1;
        template_id = MAKEINTRESOURCE(0xe7);
    } else if (route_id == 0x10) {
        route_choice = 2;
        template_id = MAKEINTRESOURCE(0xe8);
    } else {
        route_choice = 3;
        template_id = MAKEINTRESOURCE(0xe9);
    }

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChooseRouteDlgProc,
        template_id,
        (long)&route_choice);

    return route_choice;
}

// 00405f00
//
// Updates the caption text associated with a bitmap-backed display and reloads
// the indexed bitmap resource while retaining the display geometry.
void LandmarkDisplay::Set(
    unsigned int bitmap_resource_id,
    unsigned int label_string_id,
    int preserve_label_visibility)
{
    char text[100];
    LandmarkDisplay* display = this;

    LoadStringA(Main::hSuppInst, label_string_id, text, 0x63);
    if (preserve_label_visibility == 0) {
        ShowWindow(display->hLandmarkTitle, 0);
        SetWindowTextA(display->hLandmarkTitle, text);
    }

    display->landmarkDIB->LoadDIB(
        Main::hSuppInst,
        static_cast<unsigned short>(bitmap_resource_id),
        0,
        0,
        0,
        0);
}

// 0042a680
//
// Checks whether trail progress has reached a stop state, marks the global
// landmark flag for normal progress stops, and notifies the parent window for
// river-stop route nodes.
int TravelClass::CheckLocation(
    HWND owner_window,
    int* stop_state)
{
    if (*stop_state <= 0) {
        if (CUserGame::usergame->WagonCondition == 0 &&
            travelTics < travelTicsPerDay) {
            *stop_state = 0;
            atLandmark = 1;
        } else {
            *stop_state = 1;
        }

        {
            short route_node = CLandmark::landmark->landmarkID;
            if (route_node == 0x12 || route_node == 0x11) {
                PostMessageA(GetParent(owner_window), OTM_ARRIVE_IN_VALLEY, 0, 0);
            }
        }
    }

    return 0;
}

// 0042f5c0
//
// Handles WM_PAINT for the trail game dialog, applying the game palette before
// delegating the actual scene/control painting to the dialog painter object.
void PaintTravelDlg(HWND window)
{
    RECT update_rect;
    PAINTSTRUCT paint;

    if (GetUpdateRect(window, &update_rect, 0) != 0) {
        HDC dc = BeginPaint(window, &paint);
        SelectPalette(dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(dc);
        TravelClass::traveling->Display(window, dc);
        EndPaint(window, &paint);
    }
}

#pragma optimize("", on)
