#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
// HUNTING.CPP, line 140.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Stop playback before releasing the frame and sound resources shared
// by the sprites. The cursor also belongs to this dialog.
Hunt::~Hunt()
{
    sndPlaySoundA(0, 0);

    for (int i = 0; i < 20; ++i) {
        delete object[i];
    }

    {
        int remaining_pairs;
        void** resource_pair;
        int (__stdcall *free_resource)(void*);

        resource_pair = hFrame;
        remaining_pairs = 4;
        free_resource = FreeResource;

        do {
            free_resource(resource_pair[0]);
            free_resource(resource_pair[1]);
            resource_pair += 2;
            --remaining_pairs;
        } while (remaining_pairs != 0);

        free_resource(hgunshot);
        free_resource(hgunclick);
        free_resource(hhitsnd);
        free_resource(hsmhitsnd);
        free_resource(hsplash);
        free_resource(hBullet);
    }

    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    DestroyCursor(gun_sight);

    delete background;
}

#pragma optimize("", on)
