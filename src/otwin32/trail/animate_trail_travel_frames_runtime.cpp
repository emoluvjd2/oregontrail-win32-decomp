#define WIN32_LEAN_AND_MEAN
// TRVBOX.CPP. AnimateOx (Win16 18:0a17).
#include "trvbox.h"
#include "usergame.h"

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Advances the five-frame wagon animation and scrolls foreground/background
// strips at intervals derived from the distance traveled today.
void TrottyOxClass::AnimateOx(HDC hDC, unsigned long tics)
{
    const int speed_normal = 5;
    const int divideBy = CUserGame::usergame->GetMilesToday() / speed_normal;

    if ((tics & 3) == 0) {
        ++curFrame;
        curFrame %= 5;
    }

    oxFrames[curFrame].Display(hDC, 0, 0);

    if (divideBy > 0) {
        grassDelay = 4 / divideBy + 1;
    } else {
        grassDelay = 4;
    }

    if ((tics % grassDelay) == 0) {
        int x;
        const int offset = curGrassOffset;
        x = 1;
        if (offset) {
            x = offset;
        }
        dibGrass.Display(hDC, x, 0);
        curGrassOffset -= 2;
        if (curGrassOffset < 0) {
            curGrassOffset = grassWidth - 2;
        }
    }

    if (divideBy > 0) {
        mountainDelay = 10 / divideBy + 1;
    } else {
        mountainDelay = 10;
    }

    if ((tics % mountainDelay) == 0) {
        dibMountains.Display(hDC, curMountainOffset, 0);
        --curMountainOffset;
        if (curMountainOffset < 0) {
            curMountainOffset = mountainsWidth - 1;
        }
    }
}

#pragma optimize("", on)
#pragma code_seg()
