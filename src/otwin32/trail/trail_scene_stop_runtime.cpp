#include "travel_class.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "landmark.h"
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "trail_journal_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// OtHandleTrailSceneStop @ 0x0042a480. Log the arrival, select the new
// scene and stop travel before refreshing the condition display.
int TravelClass::ArrivedAtLandmark(
    HWND owner_window)
{
    CUserGame::usergame->Arrived();
    trailLog->AddEntry(CLandmark::landmark->JounalEntry());

    landmarkDisplay->Set(
        CLandmark::landmark->GetSceneID(),
        ((CLandmark::landmark->landmarkID + 0x0d) << 4),
        0);

    HWND window = owner_window;
    Stop(window);
    UpdateConditions(window);

    if (Main::musicOn != 0 &&
        simState != simmoving) {
        landmarkDisplay->
                PlayTune(window);
    }

    return 0;
}

#pragma optimize("", on)
