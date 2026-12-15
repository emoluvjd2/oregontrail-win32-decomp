#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "trail_display_windows.h"
#include "../river/river.h"
#include "trvbox.h"
#include "../app/main.h"
#include "usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRAVEL.CPP. Animate (Win16 26:0013).
// River crossings animate even when the wagon condition blocks normal travel animation.
void TravelClass::Animate(HWND hDlg)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);

    if (wagonState == rivercrossing) {
        riverCrossing->Animate(hDC, trailTics);
    } else if (!atLandmark) {
        if (!CUserGame::usergame->WagonCondition) {
            trottyOx->DisplayOx(hDC, trailTics, travelTics,
                                travelTicsPerDay, timeOfDay, 0);
        }
    } else if (!CUserGame::usergame->WagonCondition) {
        landmarkDisplay->Display(hDlg, hDC);
    }
    ReleaseDC(hDlg, hDC);
}

#pragma optimize("", on)
