#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../app/video_mode.h"
#include "../audio/playback_state.h"
#include "../audio/playback.h"
// RAFTING.CPP. Steer the raft and advance the scene between window messages.

#include <windows.h>
#include <mmsystem.h>
#include "rafting.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "../app/application_messages.h"
#include "../trail/usergame.h"

#include "../app/gendlg.h"
char *raftaccident();

static char g_raftingRockCaption_004270b0[] =
    OT_TEXT_ROCK_HIT;
static char g_raftingWaterRushWave_00427340[] = "wtrrush.wav";

static inline short IsActive(const AnimationObject& sprite)
{
    return sprite.GetStatus();
}

// Steer five pixels per tick while the pointer is outside the raft.
// Even a stationary raft can collide with a moving rock.
void Rafting::MoveRaft(HDC raftDC, int mouse_x)
{
    unsigned long timer = timeGetTime();
    unsigned long tic = object[raft]->last_time_drawn;
    if (timer - tic < object[raft]->GetTicDelta()) {
        return;
    }
    object[raft]->last_time_drawn = timer;
    if (mouse_x < 0 && object[raft]->x > 20) {
        object[raft]->x -= 5;
        object[raft]->current_frame = 2;
        goto redraw;
    }
    if (mouse_x >= 0) {
        short position;
        AnimationObject* boat = object[raft];
        position = boat->x;
        if (mouse_x > position + boat->width &&
            position + boat->width < 420) {
            boat->x = position + 5;
            object[raft]->current_frame = 0;
            goto redraw;
        }
    }
    if (mouse_x >= 0) {
        short* x = &object[raft]->x;
        short position = *x;
        int left_edge = position;
        if (mouse_x < left_edge && position > 20) {
            *x = static_cast<short>(position - 5);
            object[raft]->current_frame = 2;
            goto redraw;
        }
    }
    object[raft]->current_frame = 1;
redraw:
    collision = CheckHit(raftDC);
    RefreshObjects(raftDC, raft);
}

void Rafting::MoveRocks(HDC raftDC)
{
    AnimationObject** sprite_slot;
    int slot;
    unsigned long now = timeGetTime();
    // Top and bottom x coordinates for the twelve obstacle paths.
    int course_x[24] = {
        175, 200, 225, 240, 250, 255, 265, 270, 280, 290, 310, 340,
         55,  85, 115, 145, 175, 240, 280, 295, 325, 355, 385, 415
    };
    slot = rock1;
    sprite_slot = &object[rock1];
    do {
        AnimationObject* sprite = *sprite_slot;
        if (IsActive(*sprite)) {
            AnimationObject* timer = sprite;
            if (now - timer->last_time_drawn > timer->tic_delta) {
                short course;
                int scale;

                timer->last_time_drawn = now;

                // Rocks speed up as they approach the raft. Each vertical
                // band selects a larger drawing, from frame 6 down to 0.
                if ((*sprite_slot)->y < 70) {
                    (*sprite_slot)->y += 3;
                    (*sprite_slot)->SetCurrentFrame(6);
                } else if ((*sprite_slot)->y < 90) {
                    (*sprite_slot)->y += 4;
                    (*sprite_slot)->SetCurrentFrame(5);
                } else if ((*sprite_slot)->y < 110) {
                    (*sprite_slot)->y += 5;
                    (*sprite_slot)->SetCurrentFrame(4);
                } else if ((*sprite_slot)->y < 125) {
                    (*sprite_slot)->y += 6;
                    (*sprite_slot)->SetCurrentFrame(3);
                } else if ((*sprite_slot)->y < 135) {
                    (*sprite_slot)->y += 7;
                    (*sprite_slot)->SetCurrentFrame(2);
                } else if ((*sprite_slot)->y < 145) {
                    (*sprite_slot)->y += 7;
                    (*sprite_slot)->SetCurrentFrame(1);
                } else {
                    (*sprite_slot)->y += 7;
                    (*sprite_slot)->SetCurrentFrame(0);
                }

                // The rafting scene stores the course index in this sprite field.
                course = (*sprite_slot)->endy;
                int delta_x = course_x[course + 12] - course_x[course];
                scale = -27500 / delta_x;
                (*sprite_slot)->x =
                    static_cast<short>(
                        (((10 - (*sprite_slot)->y) * 100) +
                         ((course_x[course] - 55) * scale)) /
                        scale);

                AnimationObject* obstacle = *sprite_slot;
                if (obstacle->x + obstacle->width > 430) {
                    obstacle->x =
                        static_cast<short>(430 - obstacle->width);
                }

                if ((*sprite_slot)->y > 275) {
                    (*sprite_slot)->SetStatus(0);
                    rock_time = timeGetTime();
                    (*sprite_slot)->ClearOffscreen(
                        background,
                        offscreen);
                    unsigned int scan_slot = 0;
                    for (;;) {
                        if (scan_slot >= raft_num_objects) {
                            break;
                        }
                        AnimationObject* scan_sprite =
                            object[scan_slot];
                        if (scan_sprite->GetStatus() && slot != scan_slot) {
                            scan_sprite->CopyObject(
                                *sprite_slot,
                                offscreen,
                                background);
                        }
                        ++scan_slot;
                    }
                    (*sprite_slot)->DrawAnimationObject(
                        raftDC,
                        background,
                        offscreen);
                } else {
                    collision = CheckHit(raftDC);
                    RefreshObjects(raftDC, slot);
                }
            }
        }
        ++sprite_slot;
        ++slot;
    } while (slot <= rock3);
}

int Rafting::RaftMessageLoop(HWND hNonModalDlg)
{
    int result = 1;
    int just_crashed = 0;
    MSG msg;
    PALETTEENTRY cycle[ScreenMode::kWaterColorCount];

    GetPaletteEntries(Main::hPal, ScreenMode::kWaterCycleStart,
                      ScreenMode::kWaterColorCount, cycle);
    cycle_tic = 0;
    if (Main::cdROMversion != 0 && Main::soundOn != 0) {
        OpenMCI(
            hNonModalDlg,
            g_raftingWaterRushWave_00427340);
        PlayMCI();
    }

    while (raft_done == 0) {
        if (PeekMessageA(&msg, 0, 0, 0, PM_NOREMOVE) != 0) {
            // Leave WM_QUIT queued for the main loop.
            if (msg.message == WM_QUIT) {
                raft_done = 1;
                result = 0;
            } else {
                PeekMessageA(&msg, 0, 0, 0, PM_REMOVE);
                if (TranslateAcceleratorA(
                        msg.hwnd,
                        Main::hAccelerators,
                        &msg) == 0 &&
                    IsDialogMessageA(hNonModalDlg, &msg) == 0) {
                    TranslateMessage(&msg);
                    DispatchMessageA(&msg);
                }
            }
        } else if (animate == 1) {
            unsigned long now = timeGetTime();
            // Rotate the palette after 120 ms to animate the river without
            // redrawing its background bitmap.
            if (now - cycle_tic > 120) {
                cycle_tic = now;
                PALETTEENTRY temp = cycle[0];
                int index;
                for (index = 0; index < ScreenMode::kWaterColorCount - 1; ++index) {
                    cycle[index] = cycle[index + 1];
                }
                cycle[ScreenMode::kWaterColorCount - 1] = temp;
                AnimatePalette(Main::hPal, ScreenMode::kWaterCycleStart,
                               ScreenMode::kWaterColorCount, cycle);
            }
            if (collision == 0) {
                MoveRaft(raftDC, raft_x - raft_back_x);
                MoveCliffs(raftDC);
                raft_done = MoveLittleRaft(raftDC);
                AddRock();
                MoveRocks(raftDC);
                just_crashed = 0;
            } else if (!just_crashed) {
                just_crashed = 1;
                char *stuff = raftaccident();
                OTMessageBox(
                    hNonModalDlg,
                    stuff,
                    g_raftingRockCaption_004270b0,
                    0);
                sndPlaySoundA(0, 0);
                if (CUserGame::usergame->healthcondition[0] != CUserGame::kDead) {
                    if (Main::cdROMversion != 0 &&
                        Main::soundOn != 0) {
                        OpenMCI(
                            hNonModalDlg,
                            g_raftingWaterRushWave_00427340);
                        PlayMCI();
                    }
                    object[raft]->current_frame = 1;
                    object[collision]->SetStatus(0);
                    object[collision]->ClearOffscreen(background, offscreen);
                    object[raft]->CopyObject(
                        object[collision], offscreen, background);
                    object[collision]->DrawAnimationObject(
                        raftDC, background, offscreen);
                    rock_time = timeGetTime();
                } else {
                    raft_done = 1;
                }
                collision = 0;
            }
        }
    }

    sndPlaySoundA(0, 9);
    if (Main::cdROMversion != 0) {
        CloseMCI();
    }
    return result;
}

// RAFTING.CPP (Win16 29:17c2).
// Mouse movement sets a target for the rafting loop. Repainting restores
// the river first, then the moving sprites and the progress marker.
int __stdcall RaftDlgProc(
    HWND hDlg,
    unsigned int iMsg,
    unsigned int wParam,
    long lParam)
{
    Rafting* rafting;

    switch (iMsg) {
    case WM_DESTROY:
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        ReleaseDC(hDlg, rafting->raftDC);
        delete rafting;
        return 1;

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        // The animation loop holds its own device context between frames.
        // Release it for the background repaint, then restore the palette
        // on the replacement before redrawing the moving objects.
        ReleaseDC(hDlg, rafting->raftDC);
        PaintRaftDlg(hDlg, rafting);
        rafting->raftDC = GetDC(hDlg);
        SelectPalette(rafting->raftDC, Main::hPal, 0);
        RealizePalette(rafting->raftDC);
        for (unsigned int slot = 0; slot < raft_num_objects; ++slot) {
            rafting->RefreshObjects(rafting->raftDC, slot);
        }

        // The small progress marker is separate from the raft and three
        // rocks. Copy it over a clean patch of the background.
        rafting->little_raft->ClearOffscreen(
            rafting->background,
            rafting->offscreen);
        rafting->little_raft->CopyObject(
            rafting->little_raft,
            rafting->offscreen,
            rafting->background);
        rafting->little_raft->DrawAnimationObject(
            rafting->raftDC,
            rafting->background,
            rafting->offscreen);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND:
        SelectPalette(
            (HDC)wParam,
            Main::hPal,
            0);
        RealizePalette((HDC)wParam);
        {
            RECT rect;
            GetClientRect(hDlg, &rect);
            FillRect(
                (HDC)wParam,
                &rect,
                Main::hBackBrush);
        }
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitRaftDlg(hDlg);
        return 0;

    case WM_MOUSEMOVE:
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        // Keep the mouse position in dialog pixels. The animation loop
        // subtracts raft_back_x when it moves the raft across the water.
        rafting->raft_x = LOWORD(lParam);
        return 0;

    case MM_MCINOTIFY:
        GetWindowLongA(hDlg, DWL_USER);
        if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            PlayMCI();
        }
        return 1;

    case OTM_PAUSE:
    case OTM_PAUSE_AUDIO:
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        // Both pause messages freeze the sprites and water colors. Stop
        // the background recording and any crash sound already playing.
        rafting->animate = 0;
        if (Main::cdROMversion != 0) {
            CloseMCI();
        }
        sndPlaySoundA(0, 0);
        return 1;

    case OTM_MENU_CLOSE:
    case OTM_RESTART_TIMER:
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        rafting->animate = 1;
        // Resume the water sound only once, and only while the river is
        // visible. A minimized parent can leave its child marked visible.
        if (IsWindowVisible(hDlg) != 0 &&
            IsIconic(GetParent(hDlg)) == 0 &&
            Main::cdROMversion != 0 &&
            Main::soundOn != 0 &&
            SoundState::mci_playing == 0) {
            OpenMCI(
                hDlg,
                g_raftingWaterRushWave_00427340);
            PlayMCI();
        }
        return 1;

    case OTM_START_RAFTING:
        rafting = (Rafting*)GetWindowLongA(hDlg, DWL_USER);
        // A pending WM_QUIT makes the loop return zero. Otherwise notify
        // the parent even if nobody survived to see the arrival message.
        if (rafting->RaftMessageLoop(hDlg) != 0) {
            if (CUserGame::usergame->PeopleCount() > 0) {
                OTMessageBox(
                    hDlg,
                    OT_TEXT_RAFT_SUCCESS,
                    "Rafting End",
                    0);
            }
            PostMessageA(GetParent(hDlg), OTM_RAFTING_FINISHED, 0, 0);
        }
        return 1;
    }

    return 0;
}
