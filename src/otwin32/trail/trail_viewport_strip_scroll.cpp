// TRVBOX.CPP. UpdateLandmark (Win16 18:1823).
#include "trvbox.h"
#include "usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Estimate progress between daily mileage updates. At the destination
// the right edge of the picture stops two pixels short of the oxen.
void TrottyOxClass::UpdateLandmark(unsigned long tics, unsigned int travelTicsPerDay)
{
    const int oldLoc = landmarkLoc;
    const int estMilesToLandmark = CUserGame::usergame->MilesToNextLandmark() -
        (unsigned int)(CUserGame::usergame->GetMilesToday() * tics) / travelTicsPerDay;

    pixelsPerMile = PixelsPerMile();
    const int pixelDistance = estMilesToLandmark * pixelsPerMile;
    const int finalLoc = oxX - 2;
    if (pixelDistance > 0) {
        landmarkLoc = (finalLoc - pixelDistance) - dibLandmark.width;
    } else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }
    // DisplayOx can pass zero ticks for an event. Never back up the picture,
    // and let it catch up by at most four pixels in one frame.
    if (landmarkLoc < oldLoc) {
        landmarkLoc = oldLoc;
    }

    const int maxLoc = oldLoc + 4;
    if (landmarkLoc > maxLoc) {
        landmarkLoc = maxLoc;
    }
}

#pragma optimize("", on)
