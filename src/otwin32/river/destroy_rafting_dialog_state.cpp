#include <windows.h>
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "winmm.lib")

#include "rafting.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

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
    FreeResource(hImage[4]);

    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    GlobalUnlock(hcliffbi);
    GlobalFree(hcliffbi);

    FreeResource(hCliffs);
    FreeResource(hCrash);

    delete background;
}

#pragma optimize("", on)
