#include "../app/main.h"
#include <windows.h>
#include "trail_map_composite.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma optimize("a", on)

// MapClass::Update, 0x00406370.
// Extend the red path by one point per ten miles. curPoint is the last point drawn.
void MapClass::Update(void* window, int mileMarker)
{
    enum { milesPerPoint = 10, lastPoint = 207 };
    int nextPoint;
    int i;
    HDC dc = GetDC(window);

    SelectPalette(dc, Main::hPal, FALSE);
    RealizePalette(dc);
    SelectObject(dc, hRedPen);

    int numPts = mileMarker / milesPerPoint;
    if (numPts > lastPoint)
        numPts = lastPoint;

    i = curPoint;
    if (numPts > i) {
        while (numPts > ++i) {
            nextPoint = i;
            DrawPathPoint(dc, nextPoint - 1, nextPoint);
        }
        curPoint = numPts - 1;
    }
    ReleaseDC(window, dc);
}

#pragma optimize("", on)
