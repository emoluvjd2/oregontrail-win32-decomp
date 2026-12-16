#define WIN32_LEAN_AND_MEAN
// TRVBOX.CPP. AnimateOx (Win16 18:0a17).
#include "trvbox.h"
#include "usergame.h"

const int ox_mountain_delay = 10;
const int ox_grass_delay = 4;
const int ox_wagon_delay = 4;

// Advances the five-frame wagon animation and scrolls foreground/background
// strips at intervals derived from the distance traveled today.
void TrottyOxClass::AnimateOx(HDC hDC, unsigned long tics)
{
    int divideBy;
    const int speed_normal = 5;
    divideBy = CUserGame::usergame->GetMilesToday() / speed_normal;

    if ((tics % ox_wagon_delay) == 0) {
        ++curFrame;
        curFrame %= 5;
    }

    oxFrames[curFrame].Display(hDC, 0, 0);

    if (divideBy > 0) {
        grassDelay = ox_grass_delay / divideBy + 1;
    } else {
        grassDelay = ox_grass_delay;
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
        mountainDelay = ox_mountain_delay / divideBy + 1;
    } else {
        mountainDelay = ox_mountain_delay;
    }

    if ((tics % mountainDelay) == 0) {
        dibMountains.Display(hDC, curMountainOffset, 0);
        --curMountainOffset;
        if (curMountainOffset < 0) {
            curMountainOffset = mountainsWidth - 1;
        }
    }
}
