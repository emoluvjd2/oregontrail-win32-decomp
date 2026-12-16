#include "../app/main.h"
// Handle a mouse click in the active Hunt scene at 0x00414620.

#include "hunt_runtime_state.h"
#include "hunt_states.h"
#include "hunt_resources.h"

#include <windows.h>
#include <mmsystem.h>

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
            sndPlaySoundA(gunclick, 5);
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
        if (sprite_state == 0) {
            break;
        }
        if (sprite_state == 99) {
            return;
        }
        ++cursor;
        ++slot;
    } while (slot < 19);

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
    for (slot = 0; slot < 19; ++slot) {
        const short& sprite_state = object[slot]->status;
        if (sprite_state == 0) {
            break;
        }
        if (sprite_state == 4 || sprite_state == 6) {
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
        sndPlaySoundA(gunshot, 5);
    }

    // Count only accepted clicks and restart the twenty-second scare.
    --shots;
    ++bullets_used;
    scare_timer = timeGetTime();
}
