// HUNTING.CPP, lines 175-209. Check the monthly frequency for this animal.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "../constant.h"
#include "../app/random.h"
#include "../trail/landmark.h"
#include "../trail/usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma code_seg(".text")

// Each month has eleven probability entries in the route descriptor.
// The special value 5 requires a rain level of at least 400.
int Hunt::AnimalChance(int animal)
{
    int trans[10] = HUNT_ANIMAL_ORDER;
    const short *freq =
        CLandmark::landmark->animalfreq[CUserGame::usergame->SimTime.GetMonth()];
    short test = freq[trans[animal]];
    int base = 10;
    int distance = CUserGame::usergame->TotalMiles - CUserGame::usergame->LastHunt;

    if (distance < 20)
        base = 1;
    else if (distance < 40)
        base = 5;

    if (test != OnlyIfRain)
        return random(100) < test * base;
    if (CUserGame::usergame->GetAccumrain() >= 400) {
        base *= very_common;
        return random(100) < base;
    }
    return 0;
}

#pragma code_seg()
#pragma optimize("", on)
