// Updates and draws the two moving layers of the river-crossing scene.

#include "river.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "../trail/usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

void RiverCrossClass::Animate(HDC hDC, unsigned long tics)
{
    // RIVER.CPP, lines 26-63. The Win32 build retains the snow test but
    // drops the unused color and flag assignments.
    const COLORREF cr_snow = RGB(252, 252, 255);
    const COLORREF cr_green_grass = RGB(58, 250, 0);
    const COLORREF cr_brown_grass = RGB(220, 170, 0);
    union {
        COLORREF color;
        PALETTEENTRY entry;
    } ground;
    PALETTEENTRY* palEntry = &ground.entry;

    if (CUserGame::usergame->GetAccumsnow() > 0) {
        ground.color = cr_snow;
    } else if (CUserGame::usergame->GetAccumrain() > 20) {
        ground.color = cr_green_grass;
    } else {
        ground.color = cr_brown_grass;
    }
    palEntry->peFlags = PC_RESERVED;

    objects[right_bank_obj]->x += 2;
    ++objects[right_bank_obj]->y;
    objects[left_bank_obj]->x += 2;
    ++objects[left_bank_obj]->y;

    MoveWagon(tics);

    RefreshObject(hDC, right_bank_obj);
    RefreshObject(hDC, left_bank_obj);
    ShowWagon(hDC, tics);
}

#pragma optimize("", on)
