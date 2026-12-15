#define WINVER 0x030a
#include "../river/river.h"
#include "../river/rivmodel.h"
#include "../app/main.h"
#include "../app/gendlg.h"
#include "travel.h"
#include "trvbox.h"
#include "landmark.h"
#include "usergame.h"
#include "trail_display_windows.h"

// TRAVEL.CPP, TravelClass::InitRiverCrossing (Win16 26:2868).

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

int __stdcall RiverMethodDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

static __inline void ShowWaitCursor() {
    Main::working = 1;
    SetCursor(LoadCursorA(0, IDC_WAIT));
}

static __inline void ShowArrowCursor() {
    Main::working = 0;
    SetCursor(LoadCursorA(0, IDC_ARROW));
}

inline void TravelClass::UpdateStopDisplay(
    int keep_label)
{
    landmarkDisplay->Set(
        CLandmark::landmark->GetSceneID(),
        CLandmark::landmark->GetName(),
        keep_label);
}

static __inline int CurrentCrossingMode() {
    int mode = RiverModel::crossinganimation;
    return mode;
}

static __inline void SetMainMenuEnabled(HWND hDlg, unsigned int flags) {
    EnableMenuItem(GetMenu(GetParent(hDlg)), 0, flags);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 1, flags);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 2, flags);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 3, flags);
    DrawMenuBar(GetParent(hDlg));
}

enum RiverMethodDialog { kFerryOrGuide = 234, kFerryOnly, kGuideOnly, kNoAssistance };

// Suspend overland travel while the player chooses a crossing. Cancel
// restores the menus here. A crossing keeps them disabled until
// HandleRiverCrossingResults displays the outcome.
int TravelClass::InitRiverCrossing(
        HWND hDlg)
{
    short method = 0;
    int days;

    simState = simsuspended;
    wagonState = setuprivercrossing;
    SetButtons(hDlg, 1);
    SetMainMenuEnabled(hDlg, MF_BYPOSITION | MF_GRAYED);

    for (;;) {
        UpdateConditions(hDlg);

        LPCSTR dlgTemplate;
        if (CLandmark::landmark->FerryAvail() != 0 &&
            CLandmark::landmark->GuideAvail() != 0) {
            dlgTemplate = MAKEINTRESOURCE(kFerryOrGuide);
        } else if (CLandmark::landmark->FerryAvail() != 0) {
            dlgTemplate = MAKEINTRESOURCE(kFerryOnly);
        } else if (CLandmark::landmark->GuideAvail() != 0) {
            dlgTemplate = MAKEINTRESOURCE(kGuideOnly);
        } else {
            dlgTemplate = MAKEINTRESOURCE(kNoAssistance);
        }
        // The dialog writes the selected method through its last argument.
        // Its return value tells us whether the player canceled.
        if (ShowModalDialog(
                Main::hInstance,
                hDlg,
                (void*)RiverMethodDlgProc,
                dlgTemplate,
                (LPARAM)&method) == 0) {
            wagonState = wagonmoving;
            Stop(hDlg);
            UpdateConditions(
                    hDlg);
            SetMainMenuEnabled(hDlg, MF_BYPOSITION | MF_ENABLED);
            return 0;
        }

        days =
            SetupRiverCrossing(
                hDlg,
                method);
        // Spend preparation days at the river. Each day updates weather, food
        // and health while the waiting flag keeps the wagon in place.
        while (days > 0) {
            CUserGame::usergame->DowngradeWagonCondition(waiting, 1);

            UpdateConditions(
                    hDlg);
            WaitAtRiver(
                    hDlg);
            CUserGame::usergame->ANewDay(0);
            --days;

            UpdateStopDisplay(1);
            DisplayOxBoxCondition(hDlg);
        }

        // A rejected plan returns -1. Choosing to wait reopens the same decision
        // after one day, when conditions may have changed.
        if (days != -1 && method != waitandsee) {
            break;
        }
    }

    ShowWaitCursor();

    // Resolve losses and select the animation before showing its first frame.
    // The returned days are a new delay caused by the crossing itself.
    days =
        DoRiverCrossing(hDlg);
    if (days > 0) {
        CUserGame::usergame->DowngradeWagonCondition(delayed, days);
    }

    riverCrossing =
        new RiverCrossClass(
            hDlg,
            method,
            CurrentCrossingMode());

    ShowArrowCursor();

    travelTics = 1;
    trailTics = 1;
    tics = 1;
    atLandmark = 0;

    CUserGame::usergame->UpdateLandmark(0);

    trottyOx->SetLandmark(Main::hSuppInst, CLandmark::landmark->GetLittleBmpID());
    landmarkDisplay->Hide();
    UpdateStopDisplay(0);

    wagonState = rivercrossing;
    simState = simmoving;
    UpdateConditions(hDlg);

    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, (HPALETTE)Main::hPal, 0);
    RealizePalette(hDC);
    riverCrossing->Display(
            hDC,
            trailTics);
    ReleaseDC(hDlg, hDC);
    return 1;
}

#pragma optimize("", on)
#pragma code_seg()
