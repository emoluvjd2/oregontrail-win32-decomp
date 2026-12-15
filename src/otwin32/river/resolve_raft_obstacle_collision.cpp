#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../audio/playback.h"
#include "rafting.h"
#include <windows.h>
#include <mmsystem.h>
#include "../graphics/sprite_blitter_runtime.h"

#pragma comment(lib, "winmm.lib")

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

#pragma optimize("s", off)
#pragma optimize("t", on)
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
        hit = i;
        PlayCollisionSound(*this);
    }
    return hit;
}

#pragma optimize("", on)
