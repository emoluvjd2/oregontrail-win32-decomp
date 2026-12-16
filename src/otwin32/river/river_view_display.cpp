#define WIN32_LEAN_AND_MEAN
#include "river.h"
// River backdrop and animated overlay.

#include "../graphics/raw_indexed_bitmap_runtime.h"

// RIVER.CPP, lines 65-74.
void RiverCrossClass::Display(HDC hDC, unsigned long tics)
{
    ShowWindow(hLandmarkTitle, SW_SHOW);
    background->DrawImage(hDC, river_back_x, river_back_y);
    Animate(hDC, tics);
}
