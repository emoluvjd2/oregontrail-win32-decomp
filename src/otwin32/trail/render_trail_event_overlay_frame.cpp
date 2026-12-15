// TRVBOX.CPP. DisplayRandomEvent (Win16 18:0e86).
#include "trvbox.h"
#include "trail_event_dialog_runtime.h"
#include "trail_event_table.h"
#include "usergame.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// DisplayOx uses the argument to select this path. The actual picture
// follows the active message, even if the caller passed a different ID.
void TrottyOxClass::DisplayRandomEvent(HDC hDC, int event)
{
    switch (CurrentEvent::currentevent.eventID) {
    case kBrokenAxleEvent:
        oxEvents[0].Display(hDC, 0, 0);
        return;
    case kBrokenTongueEvent:
        oxEvents[2].Display(hDC, 0, 0);
        return;
    case kBrokenWheelEvent:
        oxEvents[1].Display(hDC, 0, 0);
        return;
    case kLostOxEvent:
        oxEvents[3].Display(hDC, 0, 0);
        return;
    case kLostTrailEvent:
    case kWrongTrailEvent:
    {
        // Losing the trail erases the wagon from the ground region.
        HBRUSH hBrush = GetGroundBrush(hDC);
        FillRgn(hDC, hGroundRgn, hBrush);
        DeleteObject(hBrush);
        return;
    }
    case kWagonFireEvent:
        oxEvents[4].Display(hDC, 0, 0);
        return;
    }

    if (CUserGame::usergame->GetOxen() <= 0) {
        oxEvents[3].Display(hDC, 0, 0);
        return;
    }

    oxFrames[curFrame].Display(hDC, 0, 0);
}

#pragma optimize("", on)
