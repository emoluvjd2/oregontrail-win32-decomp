// HUNTING.CPP. Insert a sprite in draw order, reserving room for the next shot.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Recycle the last sprite by moving pointers, keeping each image with its
// frame data. A zero depth key can still use the reserved animation slot.
int Hunt::InsertObject(int draw_order_key)
{
    AnimationObject** cursor;
    AnimationObject** scan;
    int active_count;
    int moving_count;

    active_count = 0;
    moving_count = 0;
    cursor = object;
    scan = cursor;

    for (;;) {
        short state = (*scan)->status;
        if (state == 0) {
            break;
        }

        if (state == 1) {
            ++moving_count;
        }

        ++scan;
        ++active_count;
    }

    if ((active_count > 17 || moving_count >= 4) && draw_order_key != 0) {
        return -1;
    }

    int insert_slot;
    if (draw_order_key >= 150) {
        insert_slot = 0;
        while ((*cursor)->status != 0 &&
               (*cursor)->depth < draw_order_key) {
            ++cursor;
            ++insert_slot;
        }
    } else {
        insert_slot = 0;
        while ((*cursor)->status != 0 &&
               draw_order_key < (*cursor)->depth) {
            ++cursor;
            ++insert_slot;
        }
    }

    int remaining;
    AnimationObject** tail = &object[19];
    AnimationObject* recycled_slot = *tail;
    if (insert_slot < 19) {
        remaining = 19;
        remaining -= insert_slot;
        do {
            AnimationObject* previous = tail[-1];
            --tail;
            --remaining;
            tail[1] = previous;
        } while (remaining != 0);
    }

    object[insert_slot] = recycled_slot;
    return insert_slot;
}

#pragma optimize("", on)
