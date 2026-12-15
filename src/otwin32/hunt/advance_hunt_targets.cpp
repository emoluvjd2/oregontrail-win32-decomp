#include <windows.h>
#include <mmsystem.h>
#include "../app/main.h"
// Hunt-target animation and behavior update recovered from 0x00413d20.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

int random(int limit);

static __inline short HuntSourceColumns(const AnimationObject* sprite)
{
    return (short)sprite->total_frames;
}
static __inline void SetHuntSourceFrame(AnimationObject* sprite, short frame)
{
    sprite->current_frame = frame;
}
#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)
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

/**
 * Advance every active hunt target by one timed behavior step.
 *
 * The first inactive object terminates the walk. The
 * per-target tables retain the original game's movement speeds, animation
 * lengths, and random transition probabilities.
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

    target_behavior[30] = 3;
    target_behavior[31] = 3;
    target_behavior[32] = 6;
    target_behavior[33] = 4;
    target_behavior[34] = 3;
    target_behavior[35] = 3;
    target_behavior[36] = 3;
    target_behavior[37] = 8;
    target_behavior[38] = 10;
    target_behavior[39] = 10;

    target_behavior[20] = 6;
    target_behavior[21] = 6;
    target_behavior[22] = 0;
    target_behavior[23] = 1;
    target_behavior[24] = 3;
    target_behavior[25] = 4;
    target_behavior[26] = 2;
    target_behavior[27] = 2;
    target_behavior[28] = 0;
    target_behavior[29] = 0;

    target_behavior[10] = 0;
    target_behavior[11] = 0;
    target_behavior[12] = 0;
    target_behavior[13] = 1;
    target_behavior[14] = 1;
    target_behavior[15] = 1;
    target_behavior[16] = 1;
    target_behavior[17] = 0;
    target_behavior[18] = 0;
    target_behavior[19] = 0;

    target_behavior[0] = 5;
    target_behavior[1] = 5;
    target_behavior[2] = 0;
    target_behavior[3] = 6;
    target_behavior[4] = 5;
    target_behavior[5] = 5;
    target_behavior[6] = 5;
    target_behavior[7] = 10;
    target_behavior[8] = 12;
    target_behavior[9] = 12;

    slot_index = 0;

    if (object[0]->status == 0)
    {
        return;
    }

    slot_cursor = object;
    do
    {
        previous_shot_tick = scare_timer;
        if (previous_shot_tick != 0 && timeGetTime() - previous_shot_tick > 20000UL)
        {
            scare_timer = 0;
        }

        target_state = (*slot_cursor)->status;
        if (target_state == 1 || target_state == 6 || target_state == 4 || target_state == 5)
        {
            now = timeGetTime();
            timed_sprite = *slot_cursor;
            if (timed_sprite->GetTicDelta() < now - timed_sprite->last_time_drawn)
            {
                timed_sprite->last_time_drawn = now;
                if ((*slot_cursor)->status == 5)
                {
                    target_type = (*slot_cursor)->id;
                    if (target_type >= 8)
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
                            sprite->status = 2;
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

                                (*slot_cursor)->ClearOffscreen(
                                        background,
                                        offscreen);

                                AnimationObject** redraw_cursor;
                                int redraw_slot = 0;
                                if (object[0]->status != 0)
                                {
                                    redraw_cursor = object;
                                    do
                                    {
                                        CompositeOtherHuntSprite(this, slot_index, redraw_slot,
                                                                 slot_cursor, redraw_cursor);
                                        ++redraw_cursor;
                                        ++redraw_slot;
                                    } while ((*redraw_cursor)->status != 0);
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
                        animation_frame_cursor = &sprite->current_frame;
                        next_frame = *animation_frame_cursor + 1;
                        if (target_behavior[target_type] <= next_frame)
                        {
                            sprite->status = 2;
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
                if ((*slot_cursor)->status == 6)
                {
                    if (random(100) < 1)
                    {
                        (*slot_cursor)->status = 1;
                        (*slot_cursor)->current_frame = 0;
                        random_direction = (unsigned short)random(2);
                        (*slot_cursor)->direction = random_direction;
                    }
                    else if (random(100) < 10)
                    {
                        (*slot_cursor)->status = 4;
                        SetHuntSourceFrame(*slot_cursor,
                                           (short)(HuntSourceColumns(*slot_cursor) +
                                                   (short)random(2) - 3));
                        RefreshObjects(draw_context, slot_index);
                    }
                }

                if ((*slot_cursor)->status == 4)
                {
                    if (random(100) < 1)
                    {
                        (*slot_cursor)->status = 1;
                        (*slot_cursor)->current_frame = 0;
                        random_direction = (unsigned short)random(2);
                        (*slot_cursor)->direction = random_direction;
                    }
                    else
                    {
                        if (random(100) < 1)
                        {
                            (*slot_cursor)->status = 6;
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
                if ((*slot_cursor)->status == 1 &&
                    target_behavior[(*slot_cursor)->id + 10] != 0 &&
                    random(100) < 5 && scare_timer == 0)
                {
                    (*slot_cursor)->status = 6;
                    (*slot_cursor)->current_frame =
                        (unsigned short)((*slot_cursor)->total_frames - 1);
                    RefreshObjects(draw_context, slot_index);
                }

                sprite = *slot_cursor;
                if (sprite->status == 1)
                {
                    int extra_speed;

                    next_frame = target_behavior[sprite->id + 20];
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
                        if (target_behavior[sprite->id + 30] <=
                            sprite->current_frame)
                        {
                            sprite->current_frame = 0;
                        }
                    }

                    RefreshObjects(draw_context, slot_index);
                }
            }
        }

        MoveBullet(draw_context);
        ++slot_cursor;
        ++slot_index;
    } while ((*slot_cursor)->status != 0);
}

#pragma optimize("", on)
