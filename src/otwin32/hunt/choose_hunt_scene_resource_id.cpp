#include "../app/main.h"
#include "../app/random.h"
// Hunt background selection at 0x00412ee0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime must be compiled with 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "../trail/usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Select the backdrop family from the route segment and rain level.
// Snow shifts the base ID to the second group of three backgrounds.
int Hunt::Background()
{
    int scene_resource_id = 0x4b00;
    CUserGame* journey = CUserGame::usergame;
    int route_segment = journey->GetNextLandmark();
    CUserGame* weather_journey = CUserGame::usergame;
    int rain_level = journey->Accumrain;
    int snow_cover = weather_journey->Accumsnow;

    if (Main::cdROMversion == 0) {
        if (route_segment <= 5) {
            return 0x4b00;
        }
        return 0x4b5a;
    }

    if (route_segment <= 2) {
        if (rain_level <= 0x190) {
            scene_resource_id =
                ((random(2) == 0 ? -1 : 0) & -80) + 0x4b5a;
        } else {
            scene_resource_id =
                ((random(2) == 0 ? -1 : 0) & 30) + 0x4b00;
        }

        if (route_segment <= 2) {
            goto after_region_four;
        }
    }

    if (route_segment <= 4) {
        scene_resource_id = 0x4b46;
    }

after_region_four:
    if (route_segment == 5) {
        scene_resource_id =
            ((random(2) == 0 ? -1 : 0) & -50) + 0x4b46;
    }

    if (route_segment <= 5) {
        goto maybe_snow_scene;
    }

    if (route_segment <= 9) {
        if (random(2) != 0) {
            scene_resource_id =
                ((random(2) == 0 ? -1 : 0) & -40) + 0x4b3c;
        } else {
            scene_resource_id = 0x4b28;
        }
    }

maybe_snow_scene:
    if (route_segment <= 9) {
        goto check_region_thirteen_after_scene_pick;
    }

    if (route_segment <= 0xd) {
        scene_resource_id =
            ((random(2) == 0 ? -1 : 0) & -10) + 0x4b32;
    }

check_region_thirteen_after_scene_pick:
    if (route_segment <= 0xd) {
        goto add_snow_cover;
    }

    switch (random(4)) {
    case 0:
        scene_resource_id = 0x4b28;
        break;
    case 1:
        scene_resource_id = 0x4b32;
        break;
    case 2:
        scene_resource_id = 0x4b46;
        break;
    case 3:
        scene_resource_id = 0x4b50;
        break;
    default:
        scene_resource_id = 0x4b50;
        break;
    }

add_snow_cover:
    if (snow_cover > 0) {
        scene_resource_id += 3;
    }

    return scene_resource_id;
}

#pragma optimize("", on)
