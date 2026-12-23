// Choose the background, move the animals and resolve each shot.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "../app/main.h"
#include "../app/random.h"
#include "../trail/usergame.h"
#include "../constant.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "hunting.h"
#include "hunt_scene.h"

// Select the backdrop family from the route segment and rain level.
// Snow shifts the base ID to the second group of three backgrounds.
int Hunt::Background()
{
    int base = HUNT_HILLS;
    CUserGame* journey = CUserGame::usergame;
    int landmark = journey->GetNextLandmark();
    int rain_level = journey->GetAccumrain();
    int snow_cover = journey->GetAccumsnow();

    if (Main::cdROMversion == 0) {
        if (landmark <= fort_laramie) {
            return HUNT_HILLS;
        }
        return HUNT_PRAIRIE;
    }

    if (landmark <= big_blue_river) {
        if (rain_level <= 400) {
            base = random(2) == 0 ? HUNT_ROCKY_PLAIN : HUNT_PRAIRIE;
        } else {
            base = random(2) == 0 ? HUNT_POND : HUNT_HILLS;
        }
    }

    if (landmark > big_blue_river && landmark <= chimney_rock) {
        base = HUNT_RIVER;
    }

    if (landmark == fort_laramie) {
        base = random(2) == 0 ? HUNT_RED_ROCKS : HUNT_RIVER;
    }

    // Two draws give the creek half the visits and each other scene a quarter.
    if (landmark > fort_laramie && landmark <= green_river) {
        if (random(2) != 0) {
            base = random(2) == 0 ? HUNT_RED_ROCKS : HUNT_MESAS;
        } else {
            base = HUNT_CREEK;
        }
    }

    if (landmark > green_river && landmark <= fort_boise) {
        base = random(2) == 0 ? HUNT_CREEK : HUNT_FOOTHILLS;
    }

    if (landmark > fort_boise) {
        switch (random(4)) {
        case 0:
            base = HUNT_CREEK;
            break;
        case 1:
            base = HUNT_FOOTHILLS;
            break;
        case 2:
            base = HUNT_RIVER;
            break;
        case 3:
            base = HUNT_MEADOW;
            break;
        default:
            base = HUNT_MEADOW;
            break;
        }
    }

    if (snow_cover > 0) {
        base += HUNT_SNOW_OFFSET;
    }

    return base;
}

#include "hunt_bounds.inl"

#include "hunt_water.inl"

static __inline short HuntSourceColumns(const AnimationObject* sprite)
{
    return (short)sprite->total_frames;
}

static __inline void SetHuntSourceFrame(AnimationObject* sprite, short frame)
{
    sprite->current_frame = frame;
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
    unsigned short random_direction;
    AnimationObject* sprite;
    int next_frame;
    unsigned short target_type;
    unsigned short* direction_cell;
    int target_speed[num_animals];
    int target_behavior[4 * num_animals];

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

    int slot_index = 0;

    if (object[0]->status == hunt_unused)
    {
        return;
    }

    AnimationObject** slot_cursor = object;
    do
    {
        // For twenty seconds after a shot, moving animals travel three
        // extra pixels per step and cannot enter the paused pose.
        AnimationTime previous_shot_tick = scare_timer;
        if (previous_shot_tick != 0 && timeGetTime() - previous_shot_tick > HUNT_SCARE_INTERVAL)
        {
            scare_timer = 0;
        }

        // Moving (1), paused (6), grazing (4) and falling (5) sprites
        // each have their own clock. A still sprite (2) stays on screen.
        short target_state = (*slot_cursor)->status;
        if (target_state == hunt_moving || target_state == hunt_paused ||
            target_state == hunt_grazing || target_state == hunt_falling)
        {
            AnimationTime now = timeGetTime();
            AnimationObject* timed_sprite = *slot_cursor;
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
                        if (sprite->direction == hunt_left)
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
                            if (CheckWater(slot_index) == 0)
                            {
                                if (Main::soundOn != 0)
                                {
                                    sndPlaySoundA(0, 0);
                                    sndPlaySoundA(smhitsnd, SND_ASYNC | SND_MEMORY);
                                }
                            }
                            else
                            {
                                if (Main::soundOn != 0)
                                {
                                    sndPlaySoundA(0, 0);
                                    sndPlaySoundA(splash, SND_ASYNC | SND_MEMORY);
                                }

                                // A bird that lands in water disappears. Restore the
                                // background and every overlapping sprite except this one
                                // before freeing its slot.
                                (*slot_cursor)->ClearOffscreen(background, offscreen);

                                AnimationObject** redraw_cursor;
                                int redraw_slot = 0;
                                if (object[0]->status != hunt_unused)
                                {
                                    redraw_cursor = object;
                                    do
                                    {
                                        if (redraw_slot != slot_index)
                                            (*redraw_cursor)->CopyObject(*slot_cursor, offscreen, background);
                                        ++redraw_cursor;
                                        ++redraw_slot;
                                    } while ((*redraw_cursor)->status != hunt_unused);
                                }

                                (*slot_cursor)->DrawAnimationObject(draw_context, background, offscreen);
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
                    // Here the table supplies a turn probability. Direction 0
                    // moves right and direction 1 moves left.
                    next_frame = target_behavior[sprite->id + TURN_CHANCE];
                    if (next_frame != 0 && random(100) < next_frame)
                    {
                        direction_cell = &(*slot_cursor)->direction;
                        if (*direction_cell == hunt_right)
                        {
                            *direction_cell = 1;
                        }
                        else
                        {
                            *direction_cell = 0;
                        }
                    }

                    // A startled animal travels three extra pixels per tick.
                    int extra_speed = 0;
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

// Hunt sprite redraws and active-slot recycling.

// Active sprites are stored in draw order. The first slot with state zero
// terminates both redraw passes, including when all 19 usable slots are full.
void Hunt::RefreshObjects(
    void* dc,
    int slot)
{
    AnimationObject** selected = &object[slot];

    (*selected)->ClearOffscreen(background, offscreen);

    AnimationObject** current = object;
    while ((*current)->GetStatus()) {
        (*current)->CopyObject(
            *selected,
            offscreen,
            background);
        ++current;
    }

    (*selected)->DrawAnimationObject(dc, background, offscreen);
}

// Restore the background, then put back any overlapping sprites before
// copying the old animation rectangle to the window.
void Hunt::EraseBullet(void* dc, int omitted_slot)
{
    object[omitted_slot]->ClearOffscreen(background, offscreen);

    int slot_index = 0;
    AnimationObject** current = object;
    while ((*current)->GetStatus()) {
        if (slot_index != omitted_slot) {
            (*current)->CopyObject(
                object[omitted_slot],
                offscreen,
                background);
        }

        ++current;
        ++slot_index;
    }

    object[omitted_slot]->DrawAnimationObject(dc, background, offscreen);
}

// Status 99 marks the temporary sprite. Keep its slot live until the
// collision check finishes, then recycle it for the next animation.
void Hunt::MoveBullet(void* draw_context)
{
    int slot;
    int projectile_slot;
    AnimationObject* sprite;
    AnimationTime now;
    unsigned short trajectory_mode;
    short* projectile_x_cell;
    int projectile_x;
    int projectile_y;

    projectile_slot = -1;
    slot = 0;
    do {
        short state = object[slot]->status;
        if (state == hunt_unused) {
            break;
        }
        if (state == hunt_bullet) {
            projectile_slot = slot;
        }
        ++slot;
    } while (slot < max_objects - 1);

    if (projectile_slot == -1) {
        return;
    }

    // MoveAnimal calls this once per active slot. The sprite timer
    // keeps the animation rate independent of the number of animals.
    now = timeGetTime();
    sprite = object[projectile_slot];
    if (now - sprite->last_time_drawn < sprite->tic_delta) {
        return;
    }

    sprite->last_time_drawn = now;
    trajectory_mode = object[projectile_slot]->direction;
    sprite = object[projectile_slot];
    projectile_x_cell = &sprite->x;
    projectile_x = *projectile_x_cell;
    projectile_y = sprite->y;

    // Advance the marker by eight pixels on its main axis. Use the
    // stored slope for the other coordinate. Once the marker passes
    // the click, CheckHit tests the original click position.
    switch (trajectory_mode) {
    case 0:
        projectile_y -= 8;
        if (projectile_y < bullet_end_y) {
            EraseBullet(draw_context, projectile_slot);
            CheckHit();
            RemoveObject(projectile_slot);
            return;
        }
        break;

    // Modes 1 and 4 scroll left or right across the scene.
    case 1:
        projectile_x -= 8;
        projectile_y =
            bullet_y_int + (bullet_slope * projectile_x) / 1000;
        if (projectile_x < bullet_end_x) {
            EraseBullet(draw_context, projectile_slot);
            CheckHit();
            RemoveObject(projectile_slot);
            return;
        }
        break;

    // The two steeper paths share a vertical step. The sign of the
    // slope determines the horizontal direction.
    case 2:
    case 3:
        projectile_y -= 8;
        projectile_x =
            ((projectile_y - bullet_y_int) * 1000) /
            bullet_slope;
        if (projectile_y < bullet_end_y) {
            EraseBullet(draw_context, projectile_slot);
            CheckHit();
            RemoveObject(projectile_slot);
            return;
        }
        break;

    case 4:
        projectile_x += 8;
        projectile_y =
            bullet_y_int + (bullet_slope * projectile_x) / 1000;
        if (bullet_end_x < projectile_x) {
            EraseBullet(draw_context, projectile_slot);
            CheckHit();
            RemoveObject(projectile_slot);
            return;
        }
        break;

    // Discard an unrecognized animation mode without awarding food.
    default:
        EraseBullet(draw_context, projectile_slot);
        RemoveObject(projectile_slot);
        return;
    }

    *projectile_x_cell = (short)projectile_x;
    object[projectile_slot]->y = (short)projectile_y;
    RefreshObjects(draw_context, projectile_slot);
}

// Convert the click from dialog coordinates to the play area. Reject a
// position outside that area before allocating a temporary sprite.
void Hunt::FireGun()
{
    AnimationObject** projectile_slot_cell;
    int trajectory_mode;
    int x_delta;
    int y_delta;

    // The scene begins 20 pixels from the left of the dialog and
    // 30 from the top. Leave room for the full five-pixel square.
    int shot_y_value = bullet_end_y - HUNT_BACK_Y;
    int shot_x_value = bullet_end_x - HUNT_BACK_X;
    bullet_end_y = shot_y_value;
    bullet_end_x = shot_x_value;

    if (shot_x_value <= 0) {
        return;
    }
    if (shot_x_value + 5 > HUNT_BACK_WIDTH - 1) {
        return;
    }
    if (shot_y_value <= 0) {
        return;
    }
    if (shot_y_value + 5 >= HUNT_ORIGIN_Y) {
        return;
    }

    if (shots == 0) {
        if (Main::soundOn != 0) {
            sndPlaySoundA(0, 0);
            sndPlaySoundA(gunclick, SND_ASYNC | SND_MEMORY);
        }
        return;
    }

    // Allow only one temporary sprite at a time. Ignore another
    // click while its animation is still running.
    int slot = 0;
    AnimationObject** slots = object;
    AnimationObject** cursor = slots;
    do {
        short sprite_state = (*cursor)->status;
        if (sprite_state == hunt_unused) {
            break;
        }
        if (sprite_state == hunt_bullet) {
            return;
        }
        ++cursor;
        ++slot;
    } while (slot < max_objects - 1);

    trajectory_mode = 0;
    slot = InsertObject(0);
    if (slot == -1) {
        return;
    }

    projectile_slot_cell = &object[slot];
    (*projectile_slot_cell)->depth = 0;
    (*projectile_slot_cell)->status = hunt_bullet;
    (*projectile_slot_cell)->bits =
        static_cast<unsigned char*>(bullet);
    (*projectile_slot_cell)->width = 5;
    (*projectile_slot_cell)->height = 5;
    (*projectile_slot_cell)->total_frames = 1;
    (*projectile_slot_cell)->current_frame = 0;
    (*projectile_slot_cell)->transparent_color = HUNT_TRANSPARENT;
    (*projectile_slot_cell)->tic_delta = 11;
    (*projectile_slot_cell)->id = hunt_bullet;
    (*projectile_slot_cell)->y = HUNT_ORIGIN_Y;
    (*projectile_slot_cell)->x = HUNT_ORIGIN_X;

    // The animation starts at (289, 290). Mode zero moves vertically.
    // The other modes let MoveBullet step along the longer screen axis.
    x_delta = bullet_end_x - HUNT_ORIGIN_X;
    y_delta = bullet_end_y - HUNT_ORIGIN_Y;
    if (x_delta <= -3 || x_delta >= 3) {
        if (x_delta > 0) {
            trajectory_mode = x_delta <= -y_delta ? 3 : 4;
        } else {
            trajectory_mode = y_delta <= x_delta ? 2 : 1;
        }
    }
    (*projectile_slot_cell)->direction = static_cast<unsigned short>(trajectory_mode);

    if (trajectory_mode != 0) {
        // Store the screen slope in thousandths for integer interpolation.
        int slope = (y_delta * 1000) / x_delta;
        int scaled_shot_x = bullet_end_x * slope;
        bullet_slope = slope;
        bullet_y_int = bullet_end_y + scaled_shot_x / -1000;
    }

    (*projectile_slot_cell)->InitFrameBits();

    // Restart paused and grazing animals. The center of each sprite
    // determines which side of the scene it moves toward.
    for (slot = 0; slot < max_objects - 1; ++slot) {
        const short& sprite_state = object[slot]->status;
        if (sprite_state == hunt_unused) {
            break;
        }
        if (sprite_state == hunt_grazing || sprite_state == hunt_paused) {
            object[slot]->status = hunt_moving;
            if (object[slot]->x + (object[slot]->width >> 1) > HUNT_ORIGIN_X) {
                object[slot]->direction = 0;
            } else {
                object[slot]->direction = 1;
            }
        }
    }

    if (Main::soundOn != 0) {
        sndPlaySoundA(0, 0);
        sndPlaySoundA(gunshot, SND_ASYNC | SND_MEMORY);
    }

    // Count only accepted clicks and restart the twenty-second scare.
    --shots;
    ++bullets_used;
    scare_timer = timeGetTime();
}

// Scan the sprites in reverse draw order. The first visible hit selects
// the animation frame and food award for this round.
void Hunt::CheckHit()
{
    unsigned short target_type;
    int sprite_y;
    int slot;
    short state;
    const char* sound;
    AnimationObject* sprite;
    AnimationObject** cursor;
    int projectile_slot;
    int hit_found;
    struct {
        int hit_frame[num_animals];
        int draw_order_offset[num_animals];
        int extra_meat_range[num_animals];
        int base_meat[num_animals];
    } targets;

    projectile_slot = -1;
    // Each sheet places the falling poses after the movement cycle.
    // The second table adjusts the draw depth for the new pose.
    targets.hit_frame[0] = 3;
    targets.hit_frame[1] = 3;
    targets.hit_frame[2] = 0;
    targets.hit_frame[3] = 4;
    targets.hit_frame[4] = 3;
    targets.hit_frame[5] = 3;
    targets.hit_frame[6] = 3;
    targets.hit_frame[7] = 8;
    targets.hit_frame[8] = 10;
    targets.hit_frame[9] = 10;
    targets.draw_order_offset[0] = 18;
    targets.draw_order_offset[1] = 15;
    targets.draw_order_offset[2] = 37;
    targets.draw_order_offset[3] = 32;
    targets.draw_order_offset[4] = 41;
    targets.draw_order_offset[5] = 32;
    targets.draw_order_offset[6] = 35;
    targets.draw_order_offset[7] = 22;
    targets.draw_order_offset[8] = 10;
    targets.draw_order_offset[9] = 6;

    slot = 0;
    do {
        state = object[slot]->status;
        if (state == hunt_unused) {
            break;
        }
        if (state == hunt_bullet) {
            projectile_slot = slot;
        }
        ++slot;
    } while (slot < max_objects - 1);

    if (projectile_slot == -1) {
        return;
    }

    // Start just behind the temporary sprite. A transparent pixel
    // allows a sprite farther back to be considered.
    cursor = &object[projectile_slot - 1];
    slot = projectile_slot - 1;
    hit_found = 0;
    do {
        if (slot < 0) {
            return;
        }

        sprite = *cursor;
        int shot_x_value = bullet_end_x;
        int sprite_x = sprite->x;
        // Test the entire five-pixel square against the sprite bounds,
        // then sample only its center pixel in the current frame.
        if (sprite_x <= shot_x_value &&
            shot_x_value + 5 <
                (sprite_x + sprite->width)) {
            sprite_y = sprite->y;
            int shot_y_value = bullet_end_y;
            if (sprite_y <= shot_y_value &&
                shot_y_value + 5 <
                    (sprite_y + sprite->height)) {
                int pixel_x = (shot_x_value + 2) - sprite_x;
                int pixel_y = shot_y_value - sprite_y + 2;
                int sample = sprite->GetPixel((short)pixel_x, (short)pixel_y);
                if (sample != -1) {
                    sprite = *cursor;
                    if (sprite->transparent_color != sample) {
                        // An opaque pixel ends the search even on a tumbleweed
                        // or an animal already counted. Only a live animal scores.
                        state = sprite->status;
                        if ((state == hunt_moving || state == hunt_paused || state == hunt_grazing) &&
                            sprite->id != hunt_tumbleweed) {
                            target_type = sprite->id;
                            sprite->current_frame =
                                (unsigned short)targets.hit_frame[target_type];
                            (*cursor)->status = hunt_falling;
                            sprite = *cursor;
                            sprite->depth =
                                (short)targets.draw_order_offset[sprite->id] +
                                sprite->y;
                            sprite = *cursor;
                            if (sprite->id >= hunt_first_bird) {
                                sprite->endy =
                                    (short)(230 - sprite->y);
                            }

                            // Award a fixed number of pounds plus a random amount
                            // below the limit for this species. Carrying and wagon
                            // capacity are applied later, when the hunt ends.
                            targets.base_meat[0] = 1;
                            targets.base_meat[1] = 1;
                            targets.base_meat[2] = 0;
                            targets.base_meat[3] = 250;
                            targets.base_meat[4] = 35;
                            targets.base_meat[5] = 20;
                            targets.base_meat[6] = 175;
                            targets.base_meat[7] = 90;
                            targets.base_meat[8] = 1;
                            targets.base_meat[9] = 1;
                            targets.extra_meat_range[0] = 2;
                            targets.extra_meat_range[1] = 1;
                            targets.extra_meat_range[2] = 0;
                            targets.extra_meat_range[3] = 270;
                            targets.extra_meat_range[4] = 25;
                            targets.extra_meat_range[5] = 10;
                            targets.extra_meat_range[6] = 180;
                            targets.extra_meat_range[7] = 30;
                            targets.extra_meat_range[8] = 3;
                            target_type = (*cursor)->id;
                            targets.extra_meat_range[9] = 1;
                            food_shot +=
                                targets.base_meat[target_type] +
                                random(
                                    targets.extra_meat_range[target_type]);

                            // MoveAnimal handles the sound for birds on landing.
                            if (Main::soundOn != 0 &&
                                (*cursor)->id < hunt_first_bird) {
                                sndPlaySoundA(0, 0);
                                state = (*cursor)->id;
                                if (state == hunt_rabbit || state == hunt_squirrel || state == hunt_pronghorn) {
                                    sound = smhitsnd;
                                    sndPlaySoundA(sound, SND_ASYNC | SND_MEMORY);
                                } else {
                                    sound = hitsnd;
                                    sndPlaySoundA(sound, SND_ASYNC | SND_MEMORY);
                                }
                            }
                        }
                        hit_found = 1;
                    }
                }
            }
        }

        --cursor;
        --slot;
    } while (hit_found == 0);
}

/**
 * Pump dialog messages and advance the active hunt round until its configured
 * duration expires, the dialog marks it complete, or WM_QUIT arrives.
 */
int Hunt::HuntMessageLoop(void* dialog)
{
    MSG message;
    cycle_tic = 0;
    int result = 1;
    unsigned long start_tick = timeGetTime();

    while (hunt_done == 0)
    {
        if (PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE) != 0)
        {
            if (message.message == WM_QUIT)
            {
                result = 0;
                hunt_done = 1;
            }
            else
            {
                PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
                // Handle shortcuts and dialog navigation before ordinary messages.
                if (!TranslateAccelerator(message.hwnd, Main::hAccelerators, &message) &&
                    !IsDialogMessage(dialog, &message)) {
                    TranslateMessage(&message);
                    DispatchMessage(&message);
                }
            }
        }
        else
        {
            // The timeout ends the round at the next loop test.
            if (animate == 1)
            {
                if (timeGetTime() - start_tick >= (unsigned long)(Main::huntTime * 1000))
                    hunt_done = 1;
            }

            if (animate == 1 && start_animation == 1) {
                AddAnimal();
            }

            if (start_animation == 1 && animate == 1)
            {
                // Each move tests its own timer. A bullet may hit either
                // before or after an animal moves during this idle pass.
                timeGetTime();
                MoveBullet(huntDC);
                MoveAnimal(huntDC);
                MoveBullet(huntDC);
            }
        }
    }

    return result;
}
