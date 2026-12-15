#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#include "river.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// RIVER.CPP. Restore the changed rectangle from the background, then
// copy each active sprite in array order before drawing it to the window.
void RiverCrossClass::RefreshObject(HDC hDC, int obj)
{
    AnimationObject** selected = &objects[obj];

    if (*selected != 0) {
        (*selected)->ClearOffscreen(background, offscreen);

        int i;
        AnimationObject** current;

        current = objects;
        i = num_river_objects;
        do {
            if (*current != 0 && (*current)->GetStatus() != 0) {
                (*current)->CopyObject(*selected, offscreen, background);
            }

            ++current;
            --i;
        } while (i != 0);

        (*selected)->DrawAnimationObject(hDC, background, offscreen);
    }
}

#pragma optimize("", on)
