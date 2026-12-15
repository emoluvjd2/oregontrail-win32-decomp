#include "../trail/trail_display_windows.h"
#include "playback.h"
#include "../trail/landmark.h"
#include "../app/main.h"
// Play the route cue for the active trail overlay.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include <windows.h>
#include <mmsystem.h>

#include <string.h>

#pragma intrinsic(strlen)
#pragma intrinsic(strcat)

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Look up the cue for the current landmark. The CD edition uses the
// wave filename directly. Other editions substitute the .mid extension.
void LandmarkDisplay::PlayTune(void* owner)
{
    char clip_name[20];

    if (Main::musicOn != 0) {
        if (Main::cdROMversion != 0) {
            StopMidi();
            LoadStringA(
                Main::hSuppInst,
                (unsigned int)
                    CLandmark::landmark->GetWaveNameID(),
                clip_name,
                0x13);
            OpenMCI(owner, clip_name);
            PlayMCI();
            return;
        }

        CloseMidi();
        LoadStringA(
            Main::hSuppInst,
            (unsigned int)
                CLandmark::landmark->GetWaveNameID(),
            clip_name,
            0x13);
        clip_name[strlen(clip_name) - 4] = '\0';
        strcat(clip_name, ".mid");
        OpenMidi(owner, clip_name);
        PlayMidi(0);
    }
}

#pragma optimize("", on)
