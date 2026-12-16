#include <windows.h>
#include "../app/random.h"
#include <mmsystem.h>
#include "../app/main.h"
// Semantic recovery of hunt-shot collision resolution at 0x00414860.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_states.h"
#include "hunt_animals.h"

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
                                    sndPlaySoundA(sound, 5);
                                } else {
                                    sound = hitsnd;
                                    sndPlaySoundA(sound, 5);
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
