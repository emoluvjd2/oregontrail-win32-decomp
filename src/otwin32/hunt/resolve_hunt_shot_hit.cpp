#include <windows.h>
#include "../app/random.h"
#include <mmsystem.h>
#include "../app/main.h"
// Semantic recovery of hunt-shot collision resolution at 0x00414860.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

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
        int hit_frame[10];
        int draw_order_offset[10];
        int extra_meat_range[10];
        int base_meat[10];
    } targets;

    projectile_slot = -1;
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
        if (state == 0) {
            break;
        }
        if (state == 99) {
            projectile_slot = slot;
        }
        ++slot;
    } while (slot < 19);

    if (projectile_slot == -1) {
        return;
    }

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
                        state = sprite->status;
                        if ((state == 1 || state == 6 || state == 4) &&
                            sprite->id != 2) {
                            target_type = sprite->id;
                            sprite->current_frame =
                                (unsigned short)targets.hit_frame[target_type];
                            (*cursor)->status = 5;
                            sprite = *cursor;
                            sprite->depth =
                                (short)targets.draw_order_offset[sprite->id] +
                                sprite->y;
                            sprite = *cursor;
                            if (sprite->id >= 8) {
                                sprite->endy =
                                    (short)(0xe6 - sprite->y);
                            }

                            targets.base_meat[0] = 1;
                            targets.base_meat[1] = 1;
                            targets.base_meat[2] = 0;
                            targets.base_meat[3] = 0xfa;
                            targets.base_meat[4] = 0x23;
                            targets.base_meat[5] = 0x14;
                            targets.base_meat[6] = 0xaf;
                            targets.base_meat[7] = 0x5a;
                            targets.base_meat[8] = 1;
                            targets.base_meat[9] = 1;
                            targets.extra_meat_range[0] = 2;
                            targets.extra_meat_range[1] = 1;
                            targets.extra_meat_range[2] = 0;
                            targets.extra_meat_range[3] = 0x10e;
                            targets.extra_meat_range[4] = 0x19;
                            targets.extra_meat_range[5] = 10;
                            targets.extra_meat_range[6] = 0xb4;
                            targets.extra_meat_range[7] = 0x1e;
                            targets.extra_meat_range[8] = 3;
                            target_type = (*cursor)->id;
                            targets.extra_meat_range[9] = 1;
                            food_shot +=
                                targets.base_meat[target_type] +
                                random(
                                    targets.extra_meat_range[target_type]);

                            if (Main::soundOn != 0 &&
                                (*cursor)->id < 8) {
                                sndPlaySoundA(0, 0);
                                state = (*cursor)->id;
                                if (state == 0 || state == 1 || state == 5) {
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

#pragma optimize("", on)
