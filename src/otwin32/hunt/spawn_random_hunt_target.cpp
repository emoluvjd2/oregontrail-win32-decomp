#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/random.h"
#include <mmsystem.h>
// Random hunt-target creation at 0x004129d0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

/**
 * Select and initialize one of the configured hunt targets when the spawn
 * timer and route-specific probability permit it.
 */
void Hunt::AddAnimal()
{
    int side_variant;
    int selected_slot;
    int target_type;
    int y;
    int slot;
    AnimationTime now;

    const int left_width[10] = {37, 39, 39, 58, 56, 52, 58, 52, 33, 25};
    const int left_height[10] = {23, 19, 37, 38, 47, 43, 50, 26, 38, 30};
    const int right_width[10] = {32, 36, 39, 52, 50, 48, 54, 44, 28, 22};
    const int right_height[10] = {20, 18, 37, 34, 42, 40, 47, 22, 32, 26};
    const int frame_count[10] = {5, 5, 6, 9, 9, 8, 9, 10, 12, 12};
    const int tick_interval[10] = {75, 90, 90, 200, 150, 85, 175, 125, 90, 80};

    selected_slot = random(4);
    target_type = hunt_animal[selected_slot];
    side_variant = random(2);

    now = timeGetTime();
    if (now - last_add_time < 300)
    {
        return;
    }

    last_add_time = now;
    if (!AnimalChance(target_type))
    {
        return;
    }

    if (target_type < 8)
    {
        if (side_variant == 0)
        {
            y = random(0x32 - left_height[target_type]) + 0xc3;
        }
        else
        {
            y = random(0x2f - right_height[target_type]) + 0xa0;
        }
    }
    else
    {
        if (side_variant == 0)
        {
            y = 0x28 - random(0x32 - left_height[target_type]);
        }
        else
        {
            y = 0x46 - random(0x28 - right_height[target_type]);
        }
    }

    if (side_variant == 0)
    {
        slot = InsertObject(left_height[target_type] + y - 5);
    }
    else
    {
        slot = InsertObject(right_height[target_type] + y - 5);
    }

    if (slot == -1)
    {
        return;
    }

    object[slot]->depth =
        (short)(side_variant == 0 ? y + left_height[target_type] - 5
                                  : y + right_height[target_type] - 5);
    object[slot]->status = 1;
    if (side_variant == 0)
    {
        object[slot]->bits = (unsigned char*)frame[selected_slot * 2];
        object[slot]->width = (unsigned short)left_width[target_type];
        object[slot]->height = (unsigned short)left_height[target_type];
    }
    else
    {
        object[slot]->bits =
            (unsigned char*)frame[selected_slot * 2 + 1];
        object[slot]->width = (unsigned short)right_width[target_type];
        object[slot]->height = (unsigned short)right_height[target_type];
    }

    object[slot]->total_frames = (unsigned short)frame_count[target_type];
    object[slot]->current_frame = 0;
    object[slot]->transparent_color = 0xe1;
    object[slot]->tic_delta = (unsigned long)tick_interval[target_type];
    object[slot]->id = (unsigned short)target_type;
    object[slot]->y = (short)y;

    if (target_type != 2)
    {
        if (random(2) == 0)
        {
            object[slot]->x = -60;
            object[slot]->direction = 0;
        }
        else
        {
            object[slot]->x = 640;
            object[slot]->direction = 1;
        }
    }
    else if (tumble_dir == 0)
    {
        object[slot]->x = -60;
        object[slot]->direction = 0;
    }
    else
    {
        object[slot]->x = 640;
        object[slot]->direction = 1;
    }

    object[slot]->InitFrameBits();
}

#pragma optimize("", on)
