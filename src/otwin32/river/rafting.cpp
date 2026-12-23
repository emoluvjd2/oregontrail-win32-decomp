#include "../app/main.h"
#include "rafting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

// OREGON32.DLL stores five consecutive sprite sheets between the
// background and the scrolling banks. The crash sound follows the banks.
#define RAFT_BACKGROUND   3000
#define RAFT_FIRST_SHEET  3100
#define RAFT_CLIFFS       3105
#define RAFT_CRASH_SOUND  3106
#define CLIFF_SHEET_WIDTH  (8 * 72)
#define CLIFF_SHEET_HEIGHT (2 * 76)

// Load the course and prepare a shared drawing buffer. The player controls
// the full-size raft while MoveLittleRaft tracks progress along the route.
Rafting::Rafting()
{
    int i;

    rock_time = 0;
    collision = 0;
    background = ::new Image(
        Main::hSuppInst,
        raft_back_width,
        raft_back_height,
        MAKEINTRESOURCE(RAFT_BACKGROUND));

    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, raft_max_frame_size);
    offscreen = static_cast<unsigned char*>(GlobalLock(hoffscreen));

    hCrash = LoadResource(
        Main::hSuppInst,
        FindResourceA(Main::hSuppInst, MAKEINTRESOURCE(RAFT_CRASH_SOUND), RT_RCDATA));
    crash = LockResource(hCrash);

    hCliffs = LoadResource(
        Main::hSuppInst,
        FindResourceA(Main::hSuppInst, MAKEINTRESOURCE(RAFT_CLIFFS), RT_RCDATA));
    cliffs = LockResource(hCliffs);

    // MoveCliffs takes eight frames across the bitmap, with one row of
    // 72-by-76 strips per bank. DIB_PAL_COLORS reads pal as 16-bit indices.
    hcliffbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    cliffbi = (BITMAPINFO*)GlobalLock(hcliffbi);
    cliffbi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    cliffbi->bmiHeader.biPlanes = 1;
    cliffbi->bmiHeader.biBitCount = 8;
    cliffbi->bmiHeader.biWidth = CLIFF_SHEET_WIDTH;
    cliffbi->bmiHeader.biHeight = CLIFF_SHEET_HEIGHT;
    cliffbi->bmiHeader.biCompression = BI_RGB;
    cliffbi->bmiHeader.biSizeImage = CLIFF_SHEET_WIDTH * CLIFF_SHEET_HEIGHT;
    cliffbi->bmiHeader.biXPelsPerMeter = 0;
    cliffbi->bmiHeader.biYPelsPerMeter = 0;
    cliffbi->bmiHeader.biClrImportant = 0;
    cliffbi->bmiHeader.biClrUsed = 256;

    i = 0;
    {
        unsigned short* pal =
            (unsigned short*)((char*)cliffbi +
                              cliffbi->bmiHeader.biSize);
        do {
            *pal = (short)i;
            ++pal;
            ++i;
        } while (i < 256);
    }

    cliff_frame = 0;
    cliff_tic = 0;
    for (i = 0; i < raft_num_objects; ++i) {
        object[i] = new AnimationObject;
    }

    little_raft = new AnimationObject;

    {
        unsigned int resource_id;
        for (resource_id = RAFT_FIRST_SHEET; resource_id < RAFT_CLIFFS; ++resource_id) {
            hImage[resource_id - RAFT_FIRST_SHEET] = 0;
            hImage[resource_id - RAFT_FIRST_SHEET] = LoadResource(Main::hSuppInst,
                FindResourceA(Main::hSuppInst, (LPCSTR)resource_id, RT_RCDATA));
            images[resource_id - RAFT_FIRST_SHEET] = LockResource(hImage[resource_id - RAFT_FIRST_SHEET]);
        }
    }

    // Resource order is the raft, three rocks and the progress marker.
    // Width and height are pixels per frame. Delays are in milliseconds.
    const int width[raft_marker + 1] = { 72, 54, 45, 62, 11 };
    const int height[raft_marker + 1] = { 61, 24, 23, 28, 11 };
    const int frame_count[raft_marker + 1] = { 6, 7, 7, 7, 1 };
    const int frame_delay[raft_marker + 1] = { 50, 125, 125, 125, 800 };
    for (i = 0; i < raft_num_objects; ++i) {
        object[i]->width = (short)width[i];
        object[i]->height = (short)height[i];
        object[i]->SetBits((unsigned char*)images[i]);
        object[i]->SetTotalFrames((short)frame_count[i]);
        object[i]->SetTicDelta(frame_delay[i]);
        object[i]->SetId((short)i);
        object[i]->SetTransparentColor(raft_trans_color);
        object[i]->SetDirection(0);
        object[i]->SetCurrentFrame(0);
        object[i]->x = 0;
        object[i]->y = 0;
        object[i]->SetStatus(0);
        object[i]->InitFrameBits();
    }

    // Activate the raft now. AddRock reuses the inactive rock slots.
    object[raft]->x = 250;
    object[raft]->y = 210;
    object[raft]->SetStatus(1);
    object[raft]->InitFrameBits();

    little_raft_pos = 0;
    little_raft->y = 362;
    little_raft->x = 0;
    little_raft->SetStatus(1);
    little_raft->width = width[raft_marker];
    little_raft->height = height[raft_marker];
    little_raft->SetBits((unsigned char*)images[raft_marker]);
    little_raft->SetTotalFrames(frame_count[raft_marker]);
    little_raft->SetTicDelta(frame_delay[raft_marker]);
    little_raft->SetId(raft_marker);
    little_raft->SetTransparentColor(raft_trans_color);
    little_raft->SetDirection(0);
    little_raft->SetCurrentFrame(0);
    little_raft->InitFrameBits();
}

// The progress marker uses a fifth image outside the raft and rock array.
// Stop playback before releasing the crash sound.
Rafting::~Rafting()
{
    sndPlaySoundA(0, 0);
    for (int remaining = raft_num_objects; remaining; --remaining) {
        delete object[(int)raft_num_objects - remaining];
        FreeResource(hImage[(int)raft_num_objects - remaining]);
    }

    delete little_raft;
    FreeResource(hImage[raft_marker]);

    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    GlobalUnlock(hcliffbi);
    GlobalFree(hcliffbi);

    FreeResource(hCliffs);
    FreeResource(hCrash);

    delete background;
}

// RAFTING.CPP, lines 148-161. Rebuild the changed rectangle from the
// background, then draw the rocks in reverse order and the raft last.
void Rafting::RefreshObjects(HDC raftDC, int obj)
{
    AnimationObject** selected = &object[obj];

    (*selected)->ClearOffscreen(background, offscreen);

    int j = rock3;
    AnimationObject** current = &object[rock3];
    do {
        if ((*current)->GetStatus() != 0) {
            (*current)->CopyObject(*selected, offscreen, background);
        }

        --current;
        --j;
    } while (j >= 0);

    (*selected)->DrawAnimationObject(raftDC, background, offscreen);
}
