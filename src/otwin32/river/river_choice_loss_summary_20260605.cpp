#include "../app/main.h"

#include "rafting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#pragma comment(lib, "kernel32.lib")

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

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
        MAKEINTRESOURCE(0x0bb8));

    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, raft_max_frame_size);
    offscreen = static_cast<unsigned char*>(GlobalLock(hoffscreen));

    hCrash = LoadResource(
        Main::hSuppInst,
        FindResourceA(Main::hSuppInst, MAKEINTRESOURCE(0x0c22), RT_RCDATA));
    crash = LockResource(hCrash);

    hCliffs = LoadResource(
        Main::hSuppInst,
        FindResourceA(Main::hSuppInst, MAKEINTRESOURCE(0x0c21), RT_RCDATA));
    cliffs = LockResource(hCliffs);

    // MoveCliffs takes eight frames across the bitmap, with one row of
    // 72-by-76 strips per bank. DIB_PAL_COLORS reads pal as 16-bit indices.
    hcliffbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    cliffbi = (BITMAPINFO*)GlobalLock(hcliffbi);
    cliffbi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    cliffbi->bmiHeader.biPlanes = 1;
    cliffbi->bmiHeader.biBitCount = 8;
    cliffbi->bmiHeader.biWidth = 0x240;
    cliffbi->bmiHeader.biHeight = 0x98;
    cliffbi->bmiHeader.biCompression = BI_RGB;
    cliffbi->bmiHeader.biSizeImage = 0x15600;
    cliffbi->bmiHeader.biXPelsPerMeter = 0;
    cliffbi->bmiHeader.biYPelsPerMeter = 0;
    cliffbi->bmiHeader.biClrImportant = 0;
    cliffbi->bmiHeader.biClrUsed = 0x100;

    i = 0;
    {
        unsigned short* pal =
            (unsigned short*)((char*)cliffbi +
                              cliffbi->bmiHeader.biSize);
        do {
            *pal = (short)i;
            ++pal;
            ++i;
        } while (i < 0x100);
    }

    cliff_frame = 0;
    cliff_tic = 0;
    for (i = 0; i < raft_num_objects; ++i) {
        object[i] = new AnimationObject;
    }

    little_raft = new AnimationObject;

    {
        unsigned int resource_id;
        for (resource_id = 0x0c1c; resource_id < 0x0c21; ++resource_id) {
            hImage[resource_id - 0x0c1c] = 0;
            hImage[resource_id - 0x0c1c] = LoadResource(Main::hSuppInst,
                FindResourceA(Main::hSuppInst, (LPCSTR)resource_id, RT_RCDATA));
            images[resource_id - 0x0c1c] = LockResource(hImage[resource_id - 0x0c1c]);
        }
    }

    // Resource order is the raft, three rocks and the progress marker.
    // w and h are frame dimensions in pixels, f counts frames and t is
    // the delay between updates in milliseconds.
    const int w[5] = { 72, 54, 45, 62, 11 };
    const int h[5] = { 61, 24, 23, 28, 11 };
    const int f[5] = { 6, 7, 7, 7, 1 };
    const int t[5] = { 50, 125, 125, 125, 800 };
    for (i = 0; i < 4; ++i) {
        object[i]->width = (short)w[i];
        object[i]->height = (short)h[i];
        object[i]->SetBits((unsigned char*)images[i]);
        object[i]->SetTotalFrames((short)f[i]);
        object[i]->SetTicDelta(t[i]);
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
    little_raft->width = w[4];
    little_raft->height = h[4];
    little_raft->SetBits((unsigned char*)images[4]);
    little_raft->SetTotalFrames(f[4]);
    little_raft->SetTicDelta(t[4]);
    little_raft->SetId(4);
    little_raft->SetTransparentColor(raft_trans_color);
    little_raft->SetDirection(0);
    little_raft->SetCurrentFrame(0);
    little_raft->InitFrameBits();
}

#pragma optimize("", on)
#pragma code_seg()
