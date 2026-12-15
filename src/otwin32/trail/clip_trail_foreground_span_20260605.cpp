// TRVBOX.CPP. DisplayLandmark (Win16 18:0c55).
#include "trvbox.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Advances the route-strip clip and repairs the newly exposed foreground span.
void TrottyOxClass::DisplayLandmark(HDC hDC, unsigned long tics,
                                    unsigned int travelTicsPerDay)
{
    UpdateLandmark(tics, travelTicsPerDay);

    int left = rect.left;
    int landmarkX = landmarkLoc;
    if (rect.left < landmarkLoc) {
        HBRUSH hGroundBrush;
        DIBRect fillRect;
        int right;

        dibLandmark.x = static_cast<short>(landmarkX);
        dibLandmark.Display(hDC, 0, 0);
        hGroundBrush = GetGroundBrush(hDC);
        fillRect = dibLandmark.rect;
        right = landmarkLoc;
        fillRect.left = rect.left;
        fillRect.right = right;
        FillRect(hDC, (LPCRECT)&fillRect, hGroundBrush);
        DeleteObject(hGroundBrush);
        return;
    }

    short clipped_width = dibLandmark.width;
    const int dibWidth = clipped_width;
    if (left < landmarkLoc + dibWidth) {
        clipped_width = static_cast<short>(
            clipped_width - static_cast<short>(left));
        clipped_width = static_cast<short>(
            clipped_width + static_cast<short>(landmarkX));
        dibLandmark.x = static_cast<short>(left);
        dibLandmark.width = clipped_width;
        dibLandmark.Display(
            hDC, dibWidth - static_cast<int>(clipped_width), 0);
        dibLandmark.width = static_cast<short>(dibWidth);
    }
}

#pragma optimize("", on)
