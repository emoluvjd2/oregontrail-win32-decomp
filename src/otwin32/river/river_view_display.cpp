#define WIN32_LEAN_AND_MEAN
#include "river.h"
// River backdrop and animated overlay.

#include "../graphics/raw_indexed_bitmap_runtime.h"

#pragma comment(lib, "user32.lib")

#pragma optimize("a", on)
#pragma optimize("s", off)
#pragma optimize("t", on)

// RIVER.CPP, lines 65-74.
void RiverCrossClass::Display(HDC hDC, unsigned long tics)
{
    const unsigned int river_back_x = 59, river_back_y = 1;

    ShowWindow(hLandmarkTitle, SW_SHOW);
    background->DrawImage(hDC, river_back_x, river_back_y);
    Animate(hDC, tics);
}
