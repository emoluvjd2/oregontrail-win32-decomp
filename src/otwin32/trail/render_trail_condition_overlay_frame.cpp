// TRVBOX.CPP. DisplayWagonCondition (Win16 18:0f8e).
#include "trvbox.h"
#include "usergame.h"
#include "travel_settings.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Show camp during rest or waiting. Otherwise show just the first
// problem in priority order. A delay alone has no picture.
void TrottyOxClass::DisplayWagonCondition(HDC hDC)
{
    unsigned short condition = CUserGame::usergame->GetWagonCondition();
    if ((condition & (resting | waiting)) == 0) {
        if (CUserGame::usergame->Oxen <= 0) {
            oxEvents[3].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needwheel) != 0) {
            oxEvents[1].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needtongue) != 0) {
            oxEvents[2].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needaxle) == 0) {
            return;
        }

        oxEvents[0].Display(hDC, 0, 0);
        return;
    }

    oxCamp.Display(hDC, 0, 0);
}

#pragma optimize("", on)
