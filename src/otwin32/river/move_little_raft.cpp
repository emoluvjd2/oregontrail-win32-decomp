#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
// Move the finish marker along the final bend of the rafting course (0x00426880).

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#include "rafting.h"

// Each timed step moves the small raft up six pixels and reads the next
// horizontal position from the path. Step 57 ends the trip even though
// the table has room for 60 positions.
int Rafting::MoveLittleRaft(HDC raftDC)
{
    // Each entry gives the horizontal pixel position of the marker
    // at the next bend. Its vertical spacing stays constant.
    int little_raft_path[60] = {
        540, 540, 540, 541, 541, 541, 542, 542, 542, 543,
        543, 544, 544, 544, 544, 546, 546, 546, 546, 548,
        548, 548, 550, 550, 548, 548, 547, 546, 545, 545,
        543, 543, 541, 539, 539, 537, 535, 535, 533, 533,
        530, 530, 528, 528, 527, 527, 525, 525, 524, 523,
        523, 524, 525, 525, 525, 526, 526, 526, 526, 526,
    };
    unsigned long now;

    now = timeGetTime();
    if (now - little_raft->last_time_drawn < little_raft->GetTicDelta()) {
        return 0;
    }

    // Take one step even if several intervals have elapsed. Convert the
    // path coordinate to the background origin with a one-pixel inset.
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
