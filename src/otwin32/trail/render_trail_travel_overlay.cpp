// TRVBOX.CPP. DisplayOx (Win16 18:0d92).
#include "trvbox.h"
#include "usergame.h"
#include "travel_settings.h"
#include "../app/video_mode.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// The wagon animation uses elapsed ticks. Only the moving wagon
// passes elapsed travel ticks to the landmark display.
void TrottyOxClass::DisplayOx(
    HDC hDC, unsigned long tics, unsigned long travelTics,
    unsigned int travelTicsPerDay, int timeOfDay, int event)
{
    if (event > 0) {
        DisplayRandomEvent(hDC, event);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
    } else if (CUserGame::usergame->GetWagonCondition() == wagonOK && CUserGame::usergame->GetOxen() > 0) {
        if (travelTicsPerDay > travelTics) {
            AnimateOx(hDC, tics);
            DisplayLandmark(hDC, travelTics, travelTicsPerDay);
        } else {
            oxCamp.Display(hDC, 0, 0);
            DisplayLandmark(hDC, 0, travelTicsPerDay);
        }
    } else {
        DisplayWagonCondition(hDC);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
    }

    if (ScreenMode::video_256 != 0) {
        UpdateColors(timeOfDay);
    }
}

#pragma optimize("", on)
