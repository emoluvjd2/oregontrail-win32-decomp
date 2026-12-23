/* Read both splash palettes. Later screens reuse them for the same
   logical colors, regardless of which VGA mode is active. */
#include <stddef.h>
#include <ottext.h>
#include "genus.h"
#include "screen.h"
#include "product.h"
#include "sound.h"
#include "otalloc.h"

void ShowSplash(void)
{
    long status;
    int pending = 0, lost = 0;
    void *music;
    struct ArchiveEntry entry;

    grDisplayMouse(grHIDE);
    /* Genus uses these two tables to find the nearest color when it
       converts an image to 16 or 256 colors. Only the palette for the
       active screen goes to the VGA hardware below. */
    status = pcxGetLibPalette(gxVESA_101, &archive, "SPLASH.PC8", palette256);
    status = gxSetConvertPalette(gxPAL5, palette256);
    status = pcxGetLibPalette(gxVGA_12, &archive, "SPLASH.PC4", palette16);
    status = gxSetConvertPalette(gxPAL4, palette16);

    if (screenDepth == 8) {
        status = gxSetDisplayPalette(palette256);
        status = pcxLibDisplay(&archive, "SPLASH.PC8", 0, 0, 0);
    } else {
        status = gxSetDisplayPalette(palette16);
        status = pcxLibDisplay(&archive, "SPLASH.PC4", 0, 0, 0);
    }

    /* Only the result of displaying the picture gates the wait. */
    if (status >= 0) {
#ifdef DEMO
        txSetFont(fonts[2]);
        txSetColor(colors[BLACK], colors[WHITE]);
        txSetAlign(txCENTER, txTOP);
        txPutString(OT_SPLASH_LABEL, 319, 330);
#elif defined(CD)
        if (product.identify) {
            txSetFont(fonts[2]);
            txSetColor(colors[BLACK], colors[WHITE]);
            txSetAlign(txCENTER, txTOP);
            txPutString(OT_SPLASH_LABEL, 319, 310);
            txPutString(product.licensee, 319, 330);
        }
#endif
        status = fxSetDelay(0L);
        if (CheckMidiIn() && !(status = gxFindFile(&archive, "SPLASH.XMI", &entry, gxFIRST))) {
            if ((music = AllocateMemory(entry.size)) != NULL) {
                status = gxLibBuffer(&archive, "SPLASH.XMI", 0L, entry.size, music);
                if (RegisterXmidi(music, status) && musicEnabled)
                    PlaySequence(0);
            }
        }

        /* Dismiss the splash after ten seconds or on the first click or key. */
        grSetEventMask(PRESS_EVENTS);
        gxBeginTimer(gxLOWRES);
        do {
            grGetEventStatus(&pending, &lost);
        } while (gxGetTime() <= 10000L && !pending);
        grSetEventMask(grENOEVENTS);
    }

    /* The original assumes the picture and music lookup both succeeded.
       A failed lookup can leave the pointer uninitialized here. */
    if (CheckMidiIn()) {
        MidiStop();
        if (music)
            FreeMemory(music);
    }
    grClearEvents();
    grDisplayMouse(grSHOW);
}
