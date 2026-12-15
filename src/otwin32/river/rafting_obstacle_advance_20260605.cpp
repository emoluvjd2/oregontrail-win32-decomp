#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
// Move the finish marker along the final bend of the rafting course (0x00426880).

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#pragma comment(lib, "winmm.lib")

#include "rafting.h"

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma optimize("y", on)

// Each timed step moves the small raft up six pixels and reads the next
// horizontal position from the path. Step 57 ends the trip even though
// the table has room for 60 positions.
int Rafting::MoveLittleRaft(HDC raftDC)
{
    int little_raft_path[60] = {
        0x21c,
        0x21c,
        0x21c,
        0x21d,
        0x21d,
        0x21d,
        0x21e,
        0x21e,
        0x21e,
        0x21f,
        0x21f,
        0x220,
        0x220,
        0x220,
        0x220,
        0x222,
        0x222,
        0x222,
        0x222,
        0x224,
        0x224,
        0x224,
        0x226,
        0x226,
        0x224,
        0x224,
        0x223,
        0x222,
        0x221,
        0x221,
        0x21f,
        0x21f,
        0x21d,
        0x21b,
        0x21b,
        0x219,
        0x217,
        0x217,
        0x215,
        0x215,
        0x212,
        0x212,
        0x210,
        0x210,
        0x20f,
        0x20f,
        0x20d,
        0x20d,
        0x20c,
        0x20b,
        0x20b,
        0x20c,
        0x20d,
        0x20d,
        0x20d,
        0x20e,
        0x20e,
        0x20e,
        0x20e,
        0x20e,
    };
    unsigned long now;

    now = timeGetTime();
    if (now - little_raft->last_time_drawn < little_raft->GetTicDelta()) {
        return 0;
    }

    little_raft->last_time_drawn = now;
    little_raft->y = static_cast<short>(little_raft->y - 6);
    little_raft->x = static_cast<short>(little_raft_path[little_raft_pos] - (raft_back_x - 1));
    ++little_raft_pos;
    little_raft->ClearOffscreen(
        background, offscreen);
    little_raft->CopyObject(
        little_raft, offscreen, background);
    little_raft->DrawAnimationObject(raftDC, background, offscreen);
    return little_raft_pos == 57;
}

#pragma optimize("", on)
