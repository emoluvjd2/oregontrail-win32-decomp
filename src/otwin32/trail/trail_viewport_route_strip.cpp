#include "trvbox.h"
#include "usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVBOX.CPP. SetLandmark (Win16 18:176d). Offset the picture by the
// remaining miles so its right edge ends two pixels short of the ox.
void TrottyOxClass::SetLandmark(HMODULE hInstance, int dibResID)
{
    if (dibResID != 0) {
        dibLandmark.LoadRes(hInstance, (short)dibResID);
    }

    pixelsPerMile = PixelsPerMile();
    const int pixelDistance = CUserGame::usergame->MilesToNextLandmark() * pixelsPerMile;
    const int finalLoc = oxX - 2;
    if (pixelDistance > 0) {
        landmarkLoc = finalLoc - pixelDistance - dibLandmark.width;
    } else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }
}

#pragma optimize("", on)
