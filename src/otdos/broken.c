/* The wagon can be stranded by losing its team or breaking a part. */
#include <string.h>
#include "game.h"
#include "screen.h"
#include "genus.h"
#include "otalloc.h"
#include "sound.h"

enum { WHEEL_FRAME = 1, TONGUE_FRAME, AXLE_FRAME, NO_TEAM_FRAME };
enum { FRAME_WIDTH = 66, BREAK_RATE = 9000 };

/* The caller has already checked that the wagon cannot move.
   The order of the pictures differs from the inventory order. */
int ShowBreakdown(struct Game *game)
{
    int frame;
    struct GXImage *image;

    if (!game->oxen)
        frame = NO_TEAM_FRAME;
    else if (game->brokenPart) {
        if (game->brokenPart == WHEEL + 1)
            frame = WHEEL_FRAME;
        else if (game->brokenPart == AXLE + 1)
            frame = AXLE_FRAME;
        else
            frame = TONGUE_FRAME;
    }
    LoadImage(&image, "EVENT.PCC");
    gxVirtualDisplay(image, (frame - 1) * FRAME_WIDTH, 0, 309, 76, 375, 101, gxSET);
    gxDestroyVirtual(image);
    FreeMemory(image);
    return 0;
}

/* These three effects play at 9 kHz. The driver must finish with the
   sample before its buffer can be released. */
int PlayBreakdown(int part)
{
    void *data;
    long bytes;
    struct Sample sample;
    struct ArchiveEntry entry;
    char name[26];

    if (part == WHEEL)
        strcpy(name, "WHEEL.SND");
    else if (part == AXLE)
        strcpy(name, "AXLE.SND");
    else
        strcpy(name, "TONGUE.SND");
    if (CheckIn() && !gxFindFile(&archive, name, &entry, gxFIRST)) {
        data = AllocateMemory(entry.size + 10);
        bytes = gxLibBuffer(&archive, name, 0L, entry.size, data);
        sample.data = data;
        sample.length = bytes;
        sample.rate = BREAK_RATE;
        MassageAudio(&sample);
        StopSound();
        if (soundEnabled) {
            DigPlay2(&sample);
            grDisplayMouse(grHIDE);
            WaitSound();
            grDisplayMouse(grSHOW);
        }
        FreeMemory(data);
    }
    return 0;
}
