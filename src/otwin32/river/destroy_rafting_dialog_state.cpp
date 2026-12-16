#include <windows.h>
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#include "rafting.h"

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
