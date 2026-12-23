#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../app/video_mode.h"
#include "../audio/playback_state.h"
#include "../audio/playback.h"
#include <windows.h>
#include <mmsystem.h>
#include "rafting.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "../app/application_messages.h"
#include "../trail/usergame.h"
#include "../app/gendlg.h"

char *raftaccident();

static char rockCaption[] = OT_TEXT_ROCK_HIT;
static char waterRush[] = "wtrrush.wav";

// Move each visible rock toward the raft. The rock's size and speed
// increase as it gets closer. Its y coordinate determines both.
void Rafting::MoveRocks(HDC raftDC)
{
    AnimationObject** sprite_slot;
    int slot;
    unsigned long now = timeGetTime();
    // Top and bottom x coordinates for the twelve obstacle paths.
    int course_x[2 * RAFT_ROCK_LANES] = {
        175, 200, 225, 240, 250, 255, 265, 270, 280, 290, 310, 340,
         55,  85, 115, 145, 175, 240, 280, 295, 325, 355, 385, 415
    };
    slot = rock1;
    sprite_slot = &object[rock1];
    do {
        AnimationObject* sprite = *sprite_slot;
        if (sprite->GetStatus()) {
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

                // AddRock keeps the lane number in endy. Each pair of
                // endpoints gives the slope for one path. Keep the
                // vertical change in hundredths through the division.
                course = (*sprite_slot)->endy;
                int delta_x = course_x[course + RAFT_ROCK_LANES] - course_x[course];
                scale = -(RAFT_ROCK_END_Y * 100) / delta_x;
                (*sprite_slot)->x =
                    static_cast<short>(
                        (((RAFT_ROCK_START_Y - (*sprite_slot)->y) * 100) +
                         ((course_x[course] - 55) * scale)) /
                        scale);

                AnimationObject* obstacle = *sprite_slot;
                if (obstacle->x + obstacle->width > RAFT_ROCK_RIGHT) {
                    obstacle->x =
                        static_cast<short>(RAFT_ROCK_RIGHT - obstacle->width);
                }

                if ((*sprite_slot)->y > RAFT_ROCK_END_Y) {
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

// Interrupt the rushing water on CD and play the crash from memory.
static inline void PlayCollisionSound(const Rafting& state)
{
    if (Main::soundOn != 0) {
        if (Main::cdROMversion != 0) {
            CloseMCI();
        }
        sndPlaySoundA(NULL, 0);
        sndPlaySoundA(static_cast<LPCSTR>(state.crash), SND_ASYNC | SND_MEMORY);
    }
}

int Rafting::CheckHit(HDC raftDC)
{
    int hit = 0;
    int bx, by, bw, bh;
    int i;
    int rx = object[raft]->x;
    int ry = object[raft]->y;
    int rw = object[raft]->width;
    int rh = object[raft]->height;

    // The rock narrows toward the top. The three height thresholds select
    // successively narrower insets for the horizontal overlap test.
    for (i = rock1; i <= rock3; ++i) {
        if (!object[i]->GetStatus()) {
            continue;
        }

        bx = object[i]->x;
        by = object[i]->y;
        bw = object[i]->width;
        bh = object[i]->height;
        if (ry + rh - 1 < by + 10 ||
            by + bh - 10 < ry) {
            continue;
        }
        if (ry + rh - 1 < by + 20) {
            if (rx + rw - 1 < bx + 30 ||
                bx + bw - 31 < rx) {
                continue;
            }
        }
        if (ry + rh - 1 < by + 30) {
            if (rx + rw - 1 < bx + 20 ||
                bx + bw - 21 < rx) {
                continue;
            }
        }
        if (ry + rh - 1 < by + 35) {
            if (rx + rw - 1 < bx + 15 ||
                bx + bw - 16 < rx) {
                continue;
            }
        }
        if (by + bh - 21 > ry) {
            if (rx + rw - 1 < bx + 10 ||
                bx + bw - 11 < rx) {
                continue;
            }
        }
        if (by + bh - 21 <= ry) {
            continue;
        }

        if (bx + bw / 2 > rx + rw / 2) {
            object[raft]->SetCurrentFrame(3);
        } else {
            object[raft]->SetCurrentFrame(5);
        }

        RefreshObjects(raftDC, raft);
        // Keep looking. If two rocks overlap, the last one wins.
        hit = i;
        PlayCollisionSound(*this);
    }
    return hit;
}

// Dispatch messages between animation steps. A crash pauses movement
// until the player dismisses the loss report. Leave WM_QUIT in the queue.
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
            waterRush);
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
                    rockCaption,
                    0);
                sndPlaySoundA(0, 0);
                if (CUserGame::usergame->healthcondition[0] != CUserGame::kDead) {
                    if (Main::cdROMversion != 0 &&
                        Main::soundOn != 0) {
                        OpenMCI(
                            hNonModalDlg,
                            waterRush);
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

    sndPlaySoundA(0, SND_ASYNC | SND_LOOP);
    if (Main::cdROMversion != 0) {
        CloseMCI();
    }
    return result;
}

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
                waterRush);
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
