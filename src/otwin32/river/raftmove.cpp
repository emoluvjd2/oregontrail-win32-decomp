#include <windows.h>
#include <mmsystem.h>
#include "../app/random.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "rafting.h"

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
    // A negative coordinate steers left. In the river, steer only
    // when the pointer is outside the raft. Each turn ends with the
    // same collision test and redraw, even if the raft stayed put.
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
    little_raft->ClearOffscreen(background, offscreen);
    little_raft->CopyObject(little_raft, offscreen, background);
    little_raft->DrawAnimationObject(raftDC, background, offscreen);
    return little_raft_pos == 57;
}

#define kCliffWidth 72
#define kCliffHeight 76
#define kRightBank 412
#define kLeftBank 52
#define kTop 19

// RAFTING.CPP. Both banks advance together through eight frames.
// Each column holds two 72-by-76 strips, one for each bank.
void Rafting::MoveCliffs(HDC raftDC)
{
    DWORD tick = timeGetTime();
    DWORD elapsed = tick - cliff_tic;

    if (elapsed > 300) {
        cliff_tic = tick;
        StretchDIBits(
            raftDC,
            kLeftBank,
            kTop,
            kCliffWidth,
            kCliffHeight,
            cliff_frame * kCliffWidth,
            kCliffHeight,
            kCliffWidth,
            kCliffHeight,
            cliffs,
            cliffbi,
            DIB_PAL_COLORS,
            SRCCOPY);

        StretchDIBits(
            raftDC,
            kRightBank,
            kTop,
            kCliffWidth,
            kCliffHeight,
            cliff_frame * kCliffWidth,
            0,
            kCliffWidth,
            kCliffHeight,
            cliffs,
            cliffbi,
            DIB_PAL_COLORS,
            SRCCOPY);

        ++cliff_frame;
        if (cliff_frame > 7) {
            cliff_frame = 0;
        }
    }
}

// Until the progress marker passes 50, pick a course for the last free
// rock slot. Reset the timer even when all slots are busy.
void Rafting::AddRock()
{
    unsigned int i;
    int pos = -1;

    unsigned long timer = timeGetTime();

    if (little_raft_pos > 50 || timer - rock_time < random(1000) + 2000)
        return;

    rock_time = timer;

    for (i = rock1; i < raft_num_objects; ++i) {
        if (!object[i]->GetStatus())
            pos = i;
    }

    if (pos == -1)
        return;

    // endy holds the path number until this slot leaves the screen.
    short path = (short)random(RAFT_ROCK_LANES);
    object[pos]->x = 0;
    object[pos]->endy = path;
    object[pos]->y = RAFT_ROCK_START_Y;
    object[pos]->SetStatus(1);
    object[pos]->SetDirection((short)random(2));
    object[pos]->InitFrameBits();
}
