/* The retail editions have separate endings for reaching the valley
   and losing the entire party. Both play music until the dialog closes. */
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "sound.h"
#include "otalloc.h"

int ShowValley(void)
{
    void *music;
    long bytes;
    struct Dialog *panel;
    struct ArchiveEntry entry;

    grSetMouseStyle(grCTIME, colors[WHITE]);
    grDisplayMouse(grHIDE);
    ShowImage("VALLEY.PCC", 31, 31);
    grDisplayMouse(grSHOW);

    if (CheckMidiIn() && !(bytes = gxFindFile(&archive, "VALLEY.XMI", &entry, gxFIRST))) {
        music = AllocateMemory(entry.size);
        bytes = gxLibBuffer(&archive, "VALLEY.XMI", 0L, entry.size, music);
        if (RegisterXmidi(music, bytes) && musicEnabled)
            PlaySequence(0);
    }

    grSetEventMask(PRESS_EVENTS);
    grSetMouseStyle(grCARROW, colors[WHITE]);
    panel = LoadDialog("VALLEY.CTR");
    RunDialog(panel);
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);

    /* Both endings assume the archive contained the music. If lookup
       failed, the original cleanup can test an uninitialized pointer. */
    if (CheckMidiIn()) {
        MidiStop();
        if (music)
            FreeMemory(music);
    }
    return 0;
}

int ShowDeath(void)
{
    struct GXImage *picture;
    void *music;
    long bytes;
    struct Dialog *panel;
    struct ArchiveEntry entry;

    grSetMouseStyle(grCTIME, colors[WHITE]);
    LoadImage(&picture, "DEATH.PCC");
    txSetFont(fonts[2]);

    if (CheckMidiIn() && !(bytes = gxFindFile(&archive, "DEATH.XMI", &entry, gxFIRST))) {
        music = AllocateMemory(entry.size);
        bytes = gxLibBuffer(&archive, "DEATH.XMI", 0L, entry.size, music);
        if (RegisterXmidi(music, bytes) && musicEnabled)
            PlaySequence(0);
    }

    /* Center the two lines beneath the picture. */
    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(31, 31, 606, 447, grFILL);
    txSetAlign(txCENTER, txTOP);
    txSetColor(colors[BLACK], colors[BROWN]);
    txPutString(OT_DEATH_LINE1, 320, 280);
    txPutString(OT_DEATH_LINE2, 320, 310);
    gxPutImage(picture, 0, 180, 70, gxSET);
    gxDestroyVirtual(picture);
    FreeMemory(picture);

    grSetEventMask(PRESS_EVENTS);
    grSetMouseStyle(grCARROW, colors[WHITE]);
    grDisplayMouse(grSHOW);
    txSetAlign(txLEFT, txTOP);
    panel = LoadDialog("DEATH.CTR");
    RunDialog(panel);
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);

    if (CheckMidiIn()) {
        MidiStop();
        if (music)
            FreeMemory(music);
    }
    return 0;
}
