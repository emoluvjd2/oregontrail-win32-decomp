#include "trvbox.h"
#include "../app/main.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVBOX.CPP. Display (Win16 18:0b7b).
// Paint the landscape behind the team. A grass offset of zero starts at column one.
void TrottyOxClass::Display(
    HDC hDC, unsigned long tics, unsigned long travelTics,
    unsigned int travelTicsPerDay, int timeOfDay, int event)
{
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    UpdateColors(timeOfDay);

    HBRUSH hBrush = GetSkyBrush(hDC);
    FillRgn(hDC, hSkyRgn, hBrush);
    DeleteObject(hBrush);

    hBrush = GetGroundBrush(hDC);
    FillRgn(hDC, hGroundRgn, hBrush);
    DeleteObject(hBrush);

    dibMountains.Display(hDC, curMountainOffset, 0);
    int source_x = curGrassOffset;
    int ground_source_x = 1;
    if (source_x != 0) {
        ground_source_x = source_x;
    }

    dibGrass.Display(hDC, ground_source_x, 0);
    DisplayOx(hDC, tics, travelTics, travelTicsPerDay, timeOfDay, event);
}

#pragma optimize("", on)
