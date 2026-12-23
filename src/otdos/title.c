/* The opening screen alternates between an animated title and the
   list of high scores until the player makes a choice. */
#include <stdlib.h>
/* Call the 16-bit atoi function. Borland otherwise substitutes atol. */
#undef atoi
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "sound.h"
#include "otalloc.h"
#include "legends.h"
#include "anim.h"

enum { TITLE_ITEMS = 11, CONTINUOUS = 4 };
enum { GREENHORN_MAX = 2999, ADVENTURER_MAX = 5999 };

static long lastStart, waitTime;

int ShowTitle(void);
int ReadTitle(struct Animation **items);
int AnimateTitle(struct Animation **items);

int ShowTitle(void)
{
    int choice, i;
    void *music;
    int y, x = 80;
    /* Borland stores this seven-character buffer in writable data.
       The scores screen formats both row and score in it. */
    char *number = "       ";
    struct GXImage *image;
    long start, cycle;
    struct Dialog *panel;
    int musicSize;
    long status;
    struct Input input;
    struct ArchiveEntry entry;
    struct Legends list;
    struct Font font;
    struct Animation item[TITLE_ITEMS];
    struct Animation *items[TITLE_ITEMS];

    grSetMouseStyle(grCTIME, white);
    /* The original tests the assigned status immediately and assumes
       the music file exists whenever the driver is installed. */
    if (CheckMidiIn() && !(status = gxFindFile(&archive, "TITLE.XMI", &entry, gxFIRST))) {
        music = AllocateMemory(entry.size);
        musicSize = gxLibBuffer(&archive, "TITLE.XMI", 0L, entry.size, music);
        RegisterXmidi(music, musicSize);
    }

    if (!ReadLegends(&list))
        list.count = 0;
    txLibFont(gxCMM, &archive, "SMALL.GFT", &font);
    txSetFont(&font);
    txSetColor(black, brown);
    fxSetDelay(0L);
    gxBeginTimer(gxLOWRES);

    do {
        choice = 0;
        grSetMouseStyle(grCTIME, white);
        grDisplayMouse(grHIDE);
        ShowImage("TITLE.PCC", 31, 31);
        grDisplayMouse(grSHOW);
        LoadImage(&image, "TITLEANI.PCC");
        for (i = 0; i < TITLE_ITEMS; i++) {
            item[i].image = image;
            item[i].active = 0;
            items[i] = &item[i];
        }
        ReadTitle(items);
        panel = LoadDialog("TITLE.CTR");
        ShowDialog(panel);

        start = gxGetTime();
        cycle = gxGetTime();
        grSetEventMask(PRESS_EVENTS);
        grClearEvents();
        /* The PC speaker uses the second sequence in the title music. */
        if (CheckMidiIn() &&
            (SequenceStatus() == SEQ_DONE || SequenceStatus() == SEQ_STOPPED) &&
            musicEnabled) {
            RegisterXmidi(music, musicSize);
            if (strcmp(settings.soundDriver, "IBMSND.COM"))
                PlaySequence(0);
            else
                PlaySequence(1);
        }
        grSetMouseStyle(grCARROW, white);
        lastStart = gxGetTime();
        waitTime = gxGetRandom(2000);
        do {
            AnimateTitle(items);
            if (screenDepth == 8)
                CyclePalette(&cycle, 75, 113, 121, 0);
            if (!grGetEvent(&input)) {
                if (!(choice = DialogChoice(&input, panel)))
                    start = gxGetTime();
            }
            if (CheckMidiIn() &&
                (SequenceStatus() == SEQ_DONE || SequenceStatus() == SEQ_STOPPED) &&
                musicEnabled) {
                RegisterXmidi(music, musicSize);
                if (strcmp(settings.soundDriver, "IBMSND.COM"))
                    PlaySequence(0);
                else
                    PlaySequence(1);
            }
        } while (gxElapsedTime(start) <= 30000L && !choice);
        grSetEventMask(grENOEVENTS);
        CloseDialog(panel);
        gxDestroyVirtual(image);
        FreeMemory(image);

        if (choice <= 0 || choice == EXIT_GAME) {
            choice = 0;
            grSetMouseStyle(grCTIME, white);
            grDisplayMouse(grHIDE);
            ShowImage("LEGENDS.PCC", 31, 31);
            y = 175;
            for (i = 0; i < list.count; i++) {
                itoa(i + 1, number, 10);
                strcat(number, ".");
                txPutString(number, x, y);
                txPutString(list.name[i], x + 30, y);
                if (list.score[i] > ADVENTURER_MAX)
                    txPutString(OT_RANK_HIGH, x + 300, y);
                else if (list.score[i] > GREENHORN_MAX)
                    txPutString(OT_RANK_MIDDLE, x + 300, y);
                else
                    txPutString(OT_RANK_LOW, x + 300, y);
                itoa(list.score[i], number, 10);
                txPutString(number, x + 470 - txStrWidth(number), y);
                y = y + font.height + 3;
            }
            grDisplayMouse(grSHOW);
            panel = LoadDialog("LEGEND.CTR");
            ShowDialog(panel);
            start = gxGetTime();
            grSetEventMask(PRESS_EVENTS);
            grClearEvents();
            grSetMouseStyle(grCARROW, white);
            do {
                if (!grGetEvent(&input)) {
                    if (!(choice = DialogChoice(&input, panel)))
                        start = gxGetTime();
                }
                if (CheckMidiIn() && SequenceStatus() == SEQ_DONE && musicEnabled) {
                    RegisterXmidi(music, musicSize);
                    if (strcmp(settings.soundDriver, "IBMSND.COM"))
                        PlaySequence(0);
                    else
                        PlaySequence(1);
                }
            } while (gxElapsedTime(start) <= 10000L && !choice);
            grSetEventMask(grENOEVENTS);
            CloseDialog(panel);
        }
    } while (choice <= 0 || choice == EXIT_GAME);
    if (CheckMidiIn()) {
        MidiStop();
        if (music)
            FreeMemory(music);
    }
    txFreeFont(&font);
    return choice;
}

int AnimateTitle(struct Animation **items)
{
    long now = gxGetTime();
    int i;

    for (i = 0; i < TITLE_ITEMS; i++) {
        /* Item 4 runs continuously. The other animations share one
           random start delay, reset even when no new item starts. */
        if (!items[i]->active && items[i]->number != CONTINUOUS) {
            if (gxElapsedTime(lastStart) > waitTime)
                items[i]->active = 1;
            lastStart = gxGetTime();
            waitTime = gxGetRandom(2000);
        } else if (items[i]->lastDraw + items[i]->interval <= now) {
            DrawFrame(items[i]);
            if (items[i]->frame > items[i]->lastFrame)
                items[i]->active = 0;
            items[i]->lastDraw = now;
        }
    }
    return 0;
}

/* TITLE.ANI records the destination, size, source row, delay in
   milliseconds and last frame of each animation. */
int ReadTitle(struct Animation **items)
{
    int count, i;
    char *data;
    struct ArchiveEntry entry;

    gxFindFile(&archive, "TITLE.ANI", &entry, gxFIRST);
    if ((data = AllocateMemory(entry.size + 1)) != NULL) {
        /* The original writes the terminator one byte past the allocation. */
        data[entry.size + 1] = 0;
        gxLibBuffer(&archive, "TITLE.ANI", 0L, entry.size, data);
        count = atoi(strtok(data, "\n\r"));
        for (i = 0; i < count; i++) {
            items[i]->x = atoi(strtok(NULL, ","));
            items[i]->y = atoi(strtok(NULL, "\n\r"));
            items[i]->width = atoi(strtok(NULL, ","));
            items[i]->height = atoi(strtok(NULL, "\n\r"));
            items[i]->number = i;
            items[i]->sourceY = atoi(strtok(NULL, "\n\r"));
            items[i]->lastDraw = 0;
            items[i]->interval = atoi(strtok(NULL, "\n\r"));
            items[i]->frame = 0;
            items[i]->lastFrame = atoi(strtok(NULL, "\n\r"));
        }
        FreeMemory(data);
    }
    return 0;
}
