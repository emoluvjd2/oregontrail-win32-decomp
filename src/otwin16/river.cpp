// RIVER.CPP. Rebuild each affected rectangle from the background
// and the visible objects before drawing it to the window.
#include "river.h"
#include <mmsystem.h>
// Redraw overlapping sprites in array order so the later ones appear on top.
void RiverCrossClass::RefreshObject(HDC hDC, int obj)
{
    int i;

    if (!objects[obj])
        return;

    objects[obj]->ClearOffscreen(*background, offscreen);

    for (i = 0; i < num_river_objects; i++) {
        if (objects[i])
            if (objects[i]->GetStatus())
                objects[i]->CopyObject(*objects[obj], offscreen, *background);
    }

    objects[obj]->DrawAnimationObject(hDC, *background, offscreen);
}

#ifdef OTWIN_GROUPED
#include "riverobj.cpp"
#endif

enum { IDS_SINK_SOUND = 20030 };
// Keep the new sound locked while Windows plays it asynchronously.
void RiverCrossClass::SinkSound()
{
    signed char *sndRes;

    sndPlaySound(0, 0);
    if (hSoundRes) {
        GlobalUnlock(hSoundRes);
        FreeResource(hSoundRes);
        hSoundRes = 0;
    }

    hSoundRes = LoadResource(Main::hInstance,
        FindResource(Main::hInstance,
                     MAKEINTRESOURCE(IDS_SINK_SOUND),
                     RT_RCDATA));
    if (Main::cdROMversion)
        CloseMCI();
    if (hSoundRes) {
        sndRes = (signed char *)LockResource(hSoundRes);
        sndPlaySound(sndRes, SND_ASYNC | SND_MEMORY);
    }
}

// The wagon and wreck occupy different slots. RefreshObject skips
// slots that the current outcome did not need to allocate.
// Draw the four pieces of debris last.
void RiverCrossClass::ShowWagon(HDC hDC, unsigned long tics)
{
    RefreshObject(hDC, crossing_obj);
    RefreshObject(hDC, sinking_obj);
    RefreshObject(hDC, ox_obj);
    RefreshObject(hDC, corner_obj);
    RefreshObject(hDC, barrel_obj);
    RefreshObject(hDC, hat_obj);
}

// Stop both the brief sinking effect and the longer crossing sound.
// Only the CD edition opens the latter through MCI.

void RiverCrossClass::Stop()
{
    // Neither sound starts when the player has turned sound off.
    if (Main::soundOn) {
        sndPlaySound(0, 0);
        if (Main::cdROMversion)
            StopMCI();
    }
}
