#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/main.h"
#include "../app/random.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime must be compiled with 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "../trail/usergame.h"
#include "../trail/landmark.h"
#include "../constant.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

static inline void* LoadHuntResource(HGLOBAL& handle, LPCSTR name)
{
    HRSRC resource = FindResourceA(Main::hSuppInst, name, RT_RCDATA);
    handle = LoadResource(Main::hSuppInst, resource);
    return LockResource(handle);
}

// HUNTING.CPP, line 19.
Hunt::Hunt()
{
    enum { max_animals = 4, num_animals = 10, max_objects = 20, max_frame_size = 50000 };

    int animals_picked[max_animals];
    short* freq;
    int animal;
    int rejected;
    int i;

    for (i = 0; i < max_objects; ++i) {
        object[i] = 0;
    }

    background = 0;
    food_shot = 0;
    bullets_used = 0;

    if (CUserGame::usergame->GetBullets() >= 20) {
        shots = 20;
    } else {
        shots = CUserGame::usergame->GetBullets();
    }

    background_frame = 0;
    hunt_background = Background();
    tumble_dir = random(2);
    scare_timer = 0;
    last_add_time = 0;
    gun_sight = LoadCursorA(Main::hSuppInst, MAKEINTRESOURCE(0x0960));
    arrow = LoadCursorA(0, IDC_ARROW);

    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, max_frame_size);
    offscreen = (unsigned char*)GlobalLock(hoffscreen);

    hgunshot = 0;
    gunshot = (const char*)LoadHuntResource(hgunshot, MAKEINTRESOURCE(0x09c4));

    hgunclick = 0;
    gunclick = (const char*)LoadHuntResource(hgunclick, MAKEINTRESOURCE(0x09c5));

    hhitsnd = 0;
    hitsnd = (const char*)LoadHuntResource(hhitsnd, MAKEINTRESOURCE(0x09c6));

    hsmhitsnd = 0;
    smhitsnd = (const char*)LoadHuntResource(hsmhitsnd, MAKEINTRESOURCE(0x09c7));

    splash = (const char*)LoadHuntResource(hsplash, MAKEINTRESOURCE(0x09c8));

    hBullet = 0;
    bullet = LoadHuntResource(hBullet, MAKEINTRESOURCE(0x0898));

    // Translate sprite IDs to the landmark table for this month.
    freq = CLandmark::landmark->animalfreq[CUserGame::usergame->SimTime.GetMonth()];
    short trans[num_animals] = HUNT_ANIMAL_ORDER;
    for (i = 0; i < max_animals; ++i) {
        animals_picked[i] = no_animal;
    }

    // Choose four different animals available at this location.
    i = 0;
    while (i < max_animals) {
        animal = random(num_animals);
        rejected = 0;
        for (int j = 0; j < max_animals; ++j) {
            if (animals_picked[j] == animal) {
                rejected = 1;
            }
        }

        unsigned int scene_resource = hunt_background;
        if (scene_resource >= 0x4b1e &&
            ((scene_resource < 0x4b3c || scene_resource >= 0x4b46) &&
             scene_resource < 0x4b50) &&
            animal == 2) {
            rejected = 1;
        }

        if (!rejected && freq[trans[animal]] != 0) {
            animals_picked[i++] = animal;
        }
    }

    // Each selected animal owns a pair of sheets in the 2000 and 2100 ranges.
    for (i = 0; i < max_animals; ++i) {
        hFrame[2 * i] = 0;
        animal = animals_picked[i];
        frame[2 * i] = LoadHuntResource(hFrame[2 * i], (LPCSTR)(animal + 2000));

        hFrame[2 * i + 1] = 0;
        frame[2 * i + 1] = LoadHuntResource(hFrame[2 * i + 1], (LPCSTR)(animal + 2100));

        hunt_animal[i] = animal;
    }

    for (i = 0; i < max_objects; ++i) {
        object[i] = new AnimationObject;
    }
}

#pragma optimize("", on)
