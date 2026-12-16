#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/random.h"
#include <mmsystem.h>
// Random hunt-target creation at 0x004129d0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_states.h"
#include "hunt_animals.h"
#include "hunt_resources.h"

/**
 * Select and initialize one of the configured hunt targets when the spawn
 * timer and route-specific probability permit it.
 */
void Hunt::AddAnimal()
{
    int size_index;
    int selected_slot;
    int target_type;
    int y;
    int slot;
    AnimationTime now;

    // These dimensions describe the large and small sheets for each
    // species. The direction of motion is chosen separately below.
    const int large_width[10] = {37, 39, 39, 58, 56, 52, 58, 52, 33, 25};
    const int large_height[10] = {23, 19, 37, 38, 47, 43, 50, 26, 38, 30};
    const int small_width[10] = {32, 36, 39, 52, 50, 48, 54, 44, 28, 22};
    const int small_height[10] = {20, 18, 37, 34, 42, 40, 47, 22, 32, 26};
    const int frame_count[10] = {5, 5, 6, 9, 9, 8, 9, 10, 12, 12};
    const int tick_interval[10] = {75, 90, 90, 200, 150, 85, 175, 125, 90, 80};

    // Pick one of the four loaded pairs first. Use its species ID
    // for the ten-entry tables and its slot to find the artwork.
    selected_slot = random(4);
    target_type = hunt_animal[selected_slot];
    size_index = random(2);

    now = timeGetTime();
    if (now - last_add_time < HUNT_ADD_INTERVAL)
    {
        return;
    }

    // An unsuccessful chance roll also consumes this 300 ms interval.
    last_add_time = now;
    if (!AnimalChance(target_type))
    {
        return;
    }

    // Ground sprites start in one of two vertical bands, at y = 195
    // or 160 plus a random offset. The last two species are birds and
    // start above the horizon, at or above y = 40 or 70.
    if (target_type < hunt_first_bird)
    {
        if (size_index == 0)
        {
            y = random(50 - large_height[target_type]) + 195;
        }
        else
        {
            y = random(47 - small_height[target_type]) + 160;
        }
    }
    else
    {
        if (size_index == 0)
        {
            y = 40 - random(50 - large_height[target_type]);
        }
        else
        {
            y = 70 - random(40 - small_height[target_type]);
        }
    }

    // Sort by the feet, five pixels above the bottom of the image.
    // A full scene has no slot to insert.
    if (size_index == 0)
    {
        slot = InsertObject(large_height[target_type] + y - 5);
    }
    else
    {
        slot = InsertObject(small_height[target_type] + y - 5);
    }

    if (slot == -1)
    {
        return;
    }

    object[slot]->depth =
        (short)(size_index == 0 ? y + large_height[target_type] - 5
                                : y + small_height[target_type] - 5);
    // Start moving. Each pair stores the large sheet first and the
    // small sheet second, independent of the entry edge.
    object[slot]->status = hunt_moving;
    if (size_index == 0)
    {
        object[slot]->bits = (unsigned char*)frame[selected_slot * 2];
        object[slot]->width = (unsigned short)large_width[target_type];
        object[slot]->height = (unsigned short)large_height[target_type];
    }
    else
    {
        object[slot]->bits =
            (unsigned char*)frame[selected_slot * 2 + 1];
        object[slot]->width = (unsigned short)small_width[target_type];
        object[slot]->height = (unsigned short)small_height[target_type];
    }

    object[slot]->total_frames = (unsigned short)frame_count[target_type];
    object[slot]->current_frame = 0;
    // Palette index 225 leaves the underlying scene visible.
    object[slot]->transparent_color = HUNT_TRANSPARENT;
    object[slot]->tic_delta = (unsigned long)tick_interval[target_type];
    object[slot]->id = (unsigned short)target_type;
    object[slot]->y = (short)y;

    // Start 60 pixels beyond either edge of the 580-pixel backdrop.
    // Tumbleweeds share the scene direction instead of drawing a new one.
    if (target_type != hunt_tumbleweed)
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
