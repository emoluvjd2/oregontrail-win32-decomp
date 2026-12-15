// Hunt sprite redraws and active-slot recycling.

#include "hunt_runtime_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Active sprites are stored in draw order. The first slot with state zero
// terminates both redraw passes, including when all 19 usable slots are full.
void Hunt::RefreshObjects(
    void* dc,
    int slot)
{
    AnimationObject** selected = &object[slot];

    (*selected)->ClearOffscreen(
        background,
        offscreen);

    AnimationObject** current = object;
    while ((*current)->status != 0) {
        (*current)->CopyObject(
            *selected,
            offscreen,
            background);
        ++current;
    }

    (*selected)->DrawAnimationObject(
        dc,
        background,
        offscreen);
}

// Restore the background, then put back any overlapping sprites before
// copying the old animation rectangle to the window.
void Hunt::EraseBullet(void* dc, int omitted_slot)
{
    object[omitted_slot]->ClearOffscreen(
        background,
        offscreen);

    int slot_index = 0;
    AnimationObject** current = object;
    while ((*current)->status != 0) {
        if (slot_index != omitted_slot) {
            (*current)->CopyObject(
                object[omitted_slot],
                offscreen,
                background);
        }

        ++current;
        ++slot_index;
    }

    object[omitted_slot]->DrawAnimationObject(
        dc,
        background,
        offscreen);
}

/**
 * Remove one active sprite from the ordered table, recycle its allocation at
 * the inactive tail, and mark it available for the next spawn.
 */
void Hunt::RemoveObject(
    int slot_index)
{
    int slot = slot_index;
    AnimationObject* removed = object[slot];

    while (slot < 19) {
        object[slot] = object[slot + 1];
        ++slot;
    }

    object[slot] = removed;
    removed->SetStatus(0);
}

#pragma optimize("", on)
