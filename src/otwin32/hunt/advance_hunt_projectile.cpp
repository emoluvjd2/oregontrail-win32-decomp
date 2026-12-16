#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
// Projectile update and hit-resolution dispatch at 0x00414450.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "hunt_states.h"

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
    } while (slot < 19);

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
            EraseBullet(
                draw_context,
                projectile_slot);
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
            EraseBullet(
                draw_context,
                projectile_slot);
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
            EraseBullet(
                draw_context,
                projectile_slot);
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
            EraseBullet(
                draw_context,
                projectile_slot);
            CheckHit();
            RemoveObject(projectile_slot);
            return;
        }
        break;

    // Discard an unrecognized animation mode without awarding food.
    default:
        EraseBullet(
            draw_context,
            projectile_slot);
        RemoveObject(projectile_slot);
        return;
    }

    *projectile_x_cell = (short)projectile_x;
    object[projectile_slot]->y = (short)projectile_y;
    RefreshObjects(draw_context, projectile_slot);
}
