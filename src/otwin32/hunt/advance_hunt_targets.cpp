#include <windows.h>
#include <mmsystem.h>
#include "../app/main.h"
// Hunt-target animation and behavior update recovered from 0x00413d20.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_states.h"
#include "hunt_animals.h"
#include "hunt_resources.h"

int random(int limit);

static __inline short HuntSourceColumns(const AnimationObject* sprite)
{
    return (short)sprite->total_frames;
}
static __inline void SetHuntSourceFrame(AnimationObject* sprite, short frame)
{
    sprite->current_frame = frame;
}

// Rebuild the damaged rectangle from every other sprite in draw order.
static __inline void CompositeOtherHuntSprite(Hunt* hunt,
                                              int skipped_index, int overlay_index,
                                              AnimationObject** target,
                                              AnimationObject** overlay)
{
    if (skipped_index != overlay_index)
    {
        (*overlay)->CopyObject(*target, hunt->offscreen, hunt->background);
    }
}

// Offsets into target_behavior. Each row has one entry per sprite ID.
#define FALLING_FRAMES  0
#define PAUSE_ALLOWED  10
#define TURN_CHANCE    20
#define MOVING_FRAMES  30

/**
 * Advance every active hunt target by one timed behavior step.
 *
 * The first inactive object marks the end of the active list. A sprite
 * can finish its current animation without moving to a new position.
 */
void Hunt::MoveAnimal(void* draw_context)
{
    AnimationObject* timed_sprite;
    unsigned short random_direction;
    short target_state;
    AnimationTime now;
    AnimationObject* sprite;
    int next_frame;
    unsigned short target_type;
    unsigned short* direction_cell;
    AnimationObject** slot_cursor;
    int slot_index;
    int target_speed[10];
    int target_behavior[40];
    AnimationTime previous_shot_tick;

    // Distances are pixels per animation step. The sprite ID indexes
    // all ten entries, including the tumbleweed and the two birds.
    target_speed[0] = 15;
    target_speed[1] = 15;
    target_speed[2] = 20;
    target_speed[3] = 5;
    target_speed[4] = 15;
    target_speed[5] = 20;
    target_speed[6] = 15;
    target_speed[7] = 5;
    target_speed[8] = 15;
    target_speed[9] = 20;

    // Four groups of ten share the same species order. The last group
    // limits the walking or flying loop, excluding the other poses.
    target_behavior[MOVING_FRAMES + 0] = 3;
    target_behavior[MOVING_FRAMES + 1] = 3;
    target_behavior[MOVING_FRAMES + 2] = 6;
    target_behavior[MOVING_FRAMES + 3] = 4;
    target_behavior[MOVING_FRAMES + 4] = 3;
    target_behavior[MOVING_FRAMES + 5] = 3;
    target_behavior[MOVING_FRAMES + 6] = 3;
    target_behavior[MOVING_FRAMES + 7] = 8;
    target_behavior[MOVING_FRAMES + 8] = 10;
    target_behavior[MOVING_FRAMES + 9] = 10;

    // Chance in percent of turning around on a movement step.
    target_behavior[TURN_CHANCE + 0] = 6;
    target_behavior[TURN_CHANCE + 1] = 6;
    target_behavior[TURN_CHANCE + 2] = 0;
    target_behavior[TURN_CHANCE + 3] = 1;
    target_behavior[TURN_CHANCE + 4] = 3;
    target_behavior[TURN_CHANCE + 5] = 4;
    target_behavior[TURN_CHANCE + 6] = 2;
    target_behavior[TURN_CHANCE + 7] = 2;
    target_behavior[TURN_CHANCE + 8] = 0;
    target_behavior[TURN_CHANCE + 9] = 0;

    // Only species marked here can pause and graze.
    target_behavior[PAUSE_ALLOWED + 0] = 0;
    target_behavior[PAUSE_ALLOWED + 1] = 0;
    target_behavior[PAUSE_ALLOWED + 2] = 0;
    target_behavior[PAUSE_ALLOWED + 3] = 1;
    target_behavior[PAUSE_ALLOWED + 4] = 1;
    target_behavior[PAUSE_ALLOWED + 5] = 1;
    target_behavior[PAUSE_ALLOWED + 6] = 1;
    target_behavior[PAUSE_ALLOWED + 7] = 0;
    target_behavior[PAUSE_ALLOWED + 8] = 0;
    target_behavior[PAUSE_ALLOWED + 9] = 0;

    // Frame at which the falling animation stops, exclusive.
    target_behavior[FALLING_FRAMES + 0] = 5;
    target_behavior[FALLING_FRAMES + 1] = 5;
    target_behavior[FALLING_FRAMES + 2] = 0;
    target_behavior[FALLING_FRAMES + 3] = 6;
    target_behavior[FALLING_FRAMES + 4] = 5;
    target_behavior[FALLING_FRAMES + 5] = 5;
    target_behavior[FALLING_FRAMES + 6] = 5;
    target_behavior[FALLING_FRAMES + 7] = 10;
    target_behavior[FALLING_FRAMES + 8] = 12;
    target_behavior[FALLING_FRAMES + 9] = 12;

    slot_index = 0;

    if (object[0]->status == hunt_unused)
    {
        return;
    }

    slot_cursor = object;
    do
    {
        // For twenty seconds after a shot, moving animals travel three
        // extra pixels per step and cannot enter the paused pose.
        previous_shot_tick = scare_timer;
        if (previous_shot_tick != 0 && timeGetTime() - previous_shot_tick > HUNT_SCARE_INTERVAL)
        {
            scare_timer = 0;
        }

        // Moving (1), paused (6), grazing (4) and falling (5) sprites
        // each have their own clock. A still sprite (2) stays on screen.
        target_state = (*slot_cursor)->status;
        if (target_state == hunt_moving || target_state == hunt_paused ||
            target_state == hunt_grazing || target_state == hunt_falling)
        {
            now = timeGetTime();
            timed_sprite = *slot_cursor;
            if (timed_sprite->GetTicDelta() < now - timed_sprite->last_time_drawn)
            {
                timed_sprite->last_time_drawn = now;
                if ((*slot_cursor)->status == hunt_falling)
                {
                    target_type = (*slot_cursor)->id;
                    // The two birds drift ten pixels sideways as they descend.
                    // Check the shoreline only once the bird reaches its landing height.
                    if (target_type >= hunt_first_bird)
                    {
                        sprite = *slot_cursor;
                        sprite->y += (short)(45 - (short)target_speed[target_type]);
                        sprite = *slot_cursor;
                        if (sprite->direction == 1)
                        {
                            sprite->x -= 10;
                        }
                        else
                        {
                            sprite->x += 10;
                        }

                        sprite = *slot_cursor;
                        if (sprite->endy <= sprite->y)
                        {
                            sprite->status = hunt_still;
                            (*slot_cursor)->current_frame =
                                (unsigned short)((*slot_cursor)->total_frames - 1);
                            if (CheckWater(
                                        slot_index) == 0)
                            {
                                if (Main::soundOn != 0)
                                {
                                    sndPlaySoundA(0, 0);
                                    sndPlaySoundA(smhitsnd, 5);
                                }
                            }
                            else
                            {
                                if (Main::soundOn != 0)
                                {
                                    sndPlaySoundA(0, 0);
                                    sndPlaySoundA(splash, 5);
                                }

                                // A bird that lands in water disappears. Restore the
                                // background and every overlapping sprite except this one
                                // before freeing its slot.
                                (*slot_cursor)->ClearOffscreen(
                                        background,
                                        offscreen);

                                AnimationObject** redraw_cursor;
                                int redraw_slot = 0;
                                if (object[0]->status != hunt_unused)
                                {
                                    redraw_cursor = object;
                                    do
                                    {
                                        CompositeOtherHuntSprite(this, slot_index, redraw_slot,
                                                                 slot_cursor, redraw_cursor);
                                        ++redraw_cursor;
                                        ++redraw_slot;
                                    } while ((*redraw_cursor)->status != hunt_unused);
                                }

                                (*slot_cursor)->DrawAnimationObject(
                                        draw_context,
                                        background,
                                        offscreen);
                                RemoveObject(slot_index);
                            }
                        }

                        if (CheckAnimalBounds(slot_index) == 1)
                        {
                            goto redraw_advanced_target;
                        }
                        goto advance_behavior;
                    }

                    {
                        unsigned short* animation_frame_cursor;

                        sprite = *slot_cursor;
                        // Ground animals finish their fall on the sheet. Leave
                        // the last pose visible when the next frame is out of range.
                        animation_frame_cursor = &sprite->current_frame;
                        next_frame = *animation_frame_cursor + 1;
                        if (target_behavior[FALLING_FRAMES + target_type] <= next_frame)
                        {
                            sprite->status = hunt_still;
                            goto advance_behavior;
                        }

                        *animation_frame_cursor = (unsigned short)next_frame;
                        sprite = *slot_cursor;
                        if (sprite->direction != 1)
                        {
                            sprite->x += (short)target_speed[sprite->id];
                        }
                        else
                        {
                            sprite->x -= (short)target_speed[sprite->id];
                        }

                        if (CheckAnimalBounds(slot_index) != 1)
                        {
                            goto advance_behavior;
                        }
                    }

                redraw_advanced_target:
                    RefreshObjects(draw_context, slot_index);
                }

            advance_behavior:
                // The state tests are sequential. A paused animal can start
                // grazing and run the grazing test in this same update.
                if ((*slot_cursor)->status == hunt_paused)
                {
                    if (random(100) < 1)
                    {
                        (*slot_cursor)->status = hunt_moving;
                        (*slot_cursor)->current_frame = 0;
                        random_direction = (unsigned short)random(2);
                        (*slot_cursor)->direction = random_direction;
                    }
                    else if (random(100) < 10)
                    {
                        (*slot_cursor)->status = hunt_grazing;
                        SetHuntSourceFrame(*slot_cursor,
                                           (short)(HuntSourceColumns(*slot_cursor) +
                                                   (short)random(2) - 3));
                        RefreshObjects(draw_context, slot_index);
                    }
                }

                // The last column is the paused pose. The two columns
                // immediately before it supply the two random grazing poses.
                if ((*slot_cursor)->status == hunt_grazing)
                {
                    if (random(100) < 1)
                    {
                        (*slot_cursor)->status = hunt_moving;
                        (*slot_cursor)->current_frame = 0;
                        random_direction = (unsigned short)random(2);
                        (*slot_cursor)->direction = random_direction;
                    }
                    else
                    {
                        if (random(100) < 1)
                        {
                            (*slot_cursor)->status = hunt_paused;
                            (*slot_cursor)->current_frame =
                                (unsigned short)((*slot_cursor)->total_frames - 1);
                            RefreshObjects(draw_context, slot_index);
                        }
                        else
                        {
                            if (random(100) >= 5)
                            {
                                goto after_state4_transition;
                            }

                            SetHuntSourceFrame(*slot_cursor,
                                               (short)(HuntSourceColumns(*slot_cursor) +
                                                       (short)random(2) - 3));
                            RefreshObjects(draw_context, slot_index);
                        }
                    }
                }

            after_state4_transition:
                if ((*slot_cursor)->status == hunt_moving &&
                    target_behavior[(*slot_cursor)->id + PAUSE_ALLOWED] != 0 &&
                    random(100) < 5 && scare_timer == 0)
                {
                    (*slot_cursor)->status = hunt_paused;
                    (*slot_cursor)->current_frame =
                        (unsigned short)((*slot_cursor)->total_frames - 1);
                    RefreshObjects(draw_context, slot_index);
                }

                sprite = *slot_cursor;
                if (sprite->status == hunt_moving)
                {
                    int extra_speed;

                    // Here the table supplies a turn probability. Direction 0
                    // moves right and direction 1 moves left.
                    next_frame = target_behavior[sprite->id + TURN_CHANCE];
                    if (next_frame != 0 && random(100) < next_frame)
                    {
                        direction_cell = &(*slot_cursor)->direction;
                        if (*direction_cell == 0)
                        {
                            *direction_cell = 1;
                        }
                        else
                        {
                            *direction_cell = 0;
                        }
                    }

                    extra_speed = 0;
                    if (scare_timer > 0)
                    {
                        extra_speed = 3;
                    }

                    sprite = *slot_cursor;
                    if (sprite->direction != 1)
                    {
                        sprite->x += (short)(target_speed[sprite->id] + extra_speed);
                    }
                    else
                    {
                        sprite->x -= (short)(target_speed[sprite->id] + extra_speed);
                    }

                    if (CheckAnimalBounds(slot_index) == 1)
                    {
                        ++(*slot_cursor)->current_frame;
                        sprite = *slot_cursor;
                        if (target_behavior[sprite->id + MOVING_FRAMES] <=
                            sprite->current_frame)
                        {
                            sprite->current_frame = 0;
                        }
                    }

                    RefreshObjects(draw_context, slot_index);
                }
            }
        }

        // Keep this update inside the slot loop. It runs even when
        // the current animal is still or its next frame is not due.
        MoveBullet(draw_context);
        ++slot_cursor;
        ++slot_index;
    } while ((*slot_cursor)->status != hunt_unused);
}
