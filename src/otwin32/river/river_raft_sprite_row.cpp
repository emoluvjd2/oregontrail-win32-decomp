#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#include "rafting.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// RAFTING.CPP, lines 148-161. Rebuild the changed rectangle from the
// background, then draw the rocks in reverse order and the raft last.
void Rafting::RefreshObjects(HDC raftDC, int obj)
{
    AnimationObject** selected = &object[obj];

    (*selected)->ClearOffscreen(background, offscreen);

    int j = rock3;
    AnimationObject** current = &object[rock3];
    do {
        if ((*current)->GetStatus() != 0) {
            (*current)->CopyObject(*selected, offscreen, background);
        }

        --current;
        --j;
    } while (j >= 0);

    (*selected)->DrawAnimationObject(raftDC, background, offscreen);
}

#pragma optimize("", on)
