#include "../app/main.h"
#include "../app/random.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime must be compiled with 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_scene.h"
#include "../trail/usergame.h"
#include "../constant.h"

// Select the backdrop family from the route segment and rain level.
// Snow shifts the base ID to the second group of three backgrounds.
int Hunt::Background()
{
    int base = HUNT_HILLS;
    CUserGame* journey = CUserGame::usergame;
    int landmark = journey->GetNextLandmark();
    int rain_level = journey->Accumrain;
    int snow_cover = journey->Accumsnow;

    if (Main::cdROMversion == 0) {
        if (landmark <= fort_laramie) {
            return HUNT_HILLS;
        }
        return HUNT_PRAIRIE;
    }

    if (landmark <= big_blue_river) {
        if (rain_level <= 400) {
            base = random(2) == 0 ? HUNT_ROCKY_PLAIN : HUNT_PRAIRIE;
        } else {
            base = random(2) == 0 ? HUNT_POND : HUNT_HILLS;
        }
    }

    if (landmark > big_blue_river && landmark <= chimney_rock) {
        base = HUNT_RIVER;
    }

    if (landmark == fort_laramie) {
        base = random(2) == 0 ? HUNT_RED_ROCKS : HUNT_RIVER;
    }

    // Two draws give the creek half the visits and each other scene a quarter.
    if (landmark > fort_laramie && landmark <= green_river) {
        if (random(2) != 0) {
            base = random(2) == 0 ? HUNT_RED_ROCKS : HUNT_MESAS;
        } else {
            base = HUNT_CREEK;
        }
    }

    if (landmark > green_river && landmark <= fort_boise) {
        base = random(2) == 0 ? HUNT_CREEK : HUNT_FOOTHILLS;
    }

    if (landmark > fort_boise) {
        switch (random(4)) {
        case 0:
            base = HUNT_CREEK;
            break;
        case 1:
            base = HUNT_FOOTHILLS;
            break;
        case 2:
            base = HUNT_RIVER;
            break;
        case 3:
            base = HUNT_MEADOW;
            break;
        default:
            base = HUNT_MEADOW;
            break;
        }
    }

    if (snow_cover > 0) {
        base += HUNT_SNOW_OFFSET;
    }

    return base;
}
