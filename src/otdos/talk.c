/* Talking at a landmark cycles through three people. Each portrait
   has a short speech of three paragraphs in TALK.TXT. */
#include <string.h>
#include "genus.h"
#include "screen.h"
#include "otalloc.h"

enum { SPEAKERS = 3, PARAGRAPHS = 3 };
static int speaker = 0;

int Talk(int landmark)
{
    int i, skip, x, y;
    int left, top, right, bottom;
    char name[] = "TALK0.PCC";
    char *buffer, *text;
    struct GXImage *image;
    char paragraph[128];
    struct ArchiveEntry entry;
    int portraits[18][SPEAKERS] = {
        { 1, 2, 3 },
        { 5, 2, 3 },
        { 2, 4, 1 },
        { 2, 1, 0 },
        { 4, 5, 0 },
        { 7, 4, 1 },
        { 6, 5, 1 },
        { 3, 7, 6 },
        { 5, 0, 4 },
        { 7, 1, 6 },
        { 2, 5, 6 },
        { 2, 4, 0 },
        { 4, 2, 1 },
        { 0, 5, 2 },
        { 0, 4, 2 },
        { 5, 4, 8 },
        { 1, 5, 3 },
        { 2, 1, 4 }
    };

    /* Picture numbers start at one. The dialog crops each portrait. */
    name[4] = '1' + portraits[landmark][speaker];
    LoadImage(&image, name);
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(image, 0, 0, 116, 32, 377, 232, 0);
    gxDestroyVirtual(image);
    FreeMemory(image);
    txSetFont(fonts[1]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txTOP);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(260, 50, 365, 240);
    x = 0;
    y = 0;

    gxFindFile(&archive, "TALK.TXT", &entry, gxFIRST);
    buffer = AllocateMemory(entry.size + 1);
    /* The original writes the terminator one byte past the allocation. */
    buffer[entry.size + 1] = '\0';
    gxLibBuffer(&archive, "TALK.TXT", 0L, entry.size, buffer);

    /* The text file contains all the speeches in landmark order. */
    skip = (landmark * SPEAKERS + speaker) * PARAGRAPHS;
    i = 0;
    text = _fstrtok(buffer, "\n\r");
    while (i != skip) {
        text = _fstrtok(NULL, "\n\r");
        i++;
    }
    for (i = 0; i < PARAGRAPHS; i++) {
        strcpy(paragraph, text);
        strcat(paragraph, " ");
        txWrapString(paragraph, &x, &y);
        text = _fstrtok(NULL, "\n\r");
    }
    FreeMemory(buffer);
    txSetViewPort(left, top, right, bottom);
    grDisplayMouse(grSHOW);
    if (++speaker > SPEAKERS - 1)
        speaker = 0;
    return 0;
}
