// TRAVEL.CPP. Animate the trip and record each new arrival.
#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "../app/main.h"
#include "../river/river.h"
#include "trail_display_windows.h"
#include "landmark.h"
#include "usergame.h"

// IsAtLandmark returns the flag set on reaching a landmark.
int IsAtLandmark()
{
    return TravelClass::atLandmark;
}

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

// Log the arrival and switch to the new scene before stopping the clock.
int TravelClass::ArrivedAtLandmark(HWND window)
{
    CUserGame::usergame->Arrived();
    trailLog->AddEntry(CLandmark::landmark->JounalEntry());

    landmarkDisplay->Set(
        CLandmark::landmark->GetSceneID(),
        CLandmark::landmark->GetName(),
        0);

    Stop(window);
    UpdateConditions(window);

    if (Main::musicOn != 0 &&
        simState != simmoving) {
        landmarkDisplay->PlayTune(window);
    }

    return 0;
}
