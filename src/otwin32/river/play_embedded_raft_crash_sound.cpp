#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../audio/playback.h"
#include <mmsystem.h>
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "river.h"

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "kernel32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Stop the previous sound before replacing its buffer. Keep the new
// resource available while Windows plays it asynchronously.
void RiverCrossClass::SinkSound()
{
    sndPlaySoundA(0, 0);

    void* cached_resource = hSoundRes;
    if (cached_resource != 0) {
        FreeResource(cached_resource);
        hSoundRes = 0;
    }

    HRSRC resource_info = FindResourceA(
        Main::hInstance,
        MAKEINTRESOURCE(0x4e3e),
        RT_RCDATA);
    hSoundRes =
        LoadResource(Main::hInstance, resource_info);

    if (Main::cdROMversion != 0) {
        CloseMCI();
    }

    cached_resource = hSoundRes;
    if (cached_resource != 0) {
        const char* sound = (const char*)LockResource(cached_resource);
        sndPlaySound(sound, SND_ASYNC | SND_MEMORY);
    }
}

#pragma optimize("", on)
