#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
// Projectile update and hit-resolution dispatch at 0x00414450.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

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

#pragma optimize("", on)
