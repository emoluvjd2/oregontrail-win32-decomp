// HUNTING.CPP. Insert a sprite in draw order, reserving room for the next shot.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_states.h"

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

    // The first unused slot ends the active list. A stationary sprite
    // still takes a slot but does not count toward the four moving ones.
    for (;;) {
        short state = (*scan)->status;
        if (state == hunt_unused) {
            break;
        }

        if (state == hunt_moving) {
            ++moving_count;
        }

        ++scan;
        ++active_count;
    }

    // Reserve a slot for the shot and one for the end of the list.
    if ((active_count > max_objects - 3 || moving_count >= max_moving) &&
        draw_order_key != 0) {
        return -1;
    }

    int insert_slot;
    // The two depth ranges use opposite comparisons. Equal keys stop
    // either scan, putting the new sprite ahead of the old one.
    if (draw_order_key >= 150) {
        insert_slot = 0;
        while ((*cursor)->status != hunt_unused &&
               (*cursor)->depth < draw_order_key) {
            ++cursor;
            ++insert_slot;
        }
    } else {
        insert_slot = 0;
        while ((*cursor)->status != hunt_unused &&
               draw_order_key < (*cursor)->depth) {
            ++cursor;
            ++insert_slot;
        }
    }

    int remaining;
    // Keep the last pointer before shifting. Working backward lets each
    // object retain its own frame buffers as the order changes.
    AnimationObject** tail = &object[max_objects - 1];
    AnimationObject* recycled_slot = *tail;
    if (insert_slot < max_objects - 1) {
        remaining = max_objects - 1;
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
