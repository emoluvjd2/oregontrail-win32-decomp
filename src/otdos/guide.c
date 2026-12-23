/* The trail guide has an alphabetical index and one page per topic. */
#include <ottext.h>
#include "dialog.h"
#include "otalloc.h"
#include "screen.h"

enum { indexButton = 32000, chooseTopic, returnToPage, nextPage, previousPage };
enum { topicList = 99 };
static char *topics[] = { OT_GUIDE_TOPICS };
enum { topicCount = sizeof(topics) / sizeof(topics[0]) };
static int page;
static char *guide;

int GuideChoice(struct Input *input, struct Dialog **panel);
int DrawGuide(struct Dialog *panel);
int ShowGuide(struct Dialog **panel);

int GuideChoice(struct Input *input, struct Dialog **panel)
{
    int choice;

    if (input) {
        choice = DialogChoice(input, *panel);
        if (choice > 0) {
            switch (choice) {
            case indexButton:
                CloseDialog(*panel);
                *panel = LoadDialog("INDEX.CTR");
                SetList(topicList, *panel, topicCount, topics, page);
                ShowDialog(*panel);
                break;
            case nextPage:
                if (page < topicCount - 1) {
                    page++;
                    DrawGuide(*panel);
                }
                break;
            case previousPage:
                if (page > 0) {
                    page--;
                    DrawGuide(*panel);
                }
                break;
            case chooseTopic:
                page = GetList(topicList, *panel);
                /* Fall through to replace the index with the chosen page. */
            case returnToPage:
                CloseDialog(*panel);
                ShowGuide(panel);
                break;
            }
        }
    }
    return 0;
}

int DrawGuide(struct Dialog *panel)
{
    char *cursor, *line;
    int left, right, top, bottom;
    int x, y, i;

    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, brown, grOPAQUE);
    grDrawRect(125, 40, 350, 55, grFILL);
    grDrawRect(120, 70, 350, 197, grFILL);
    txSetFont(fonts[2]);
    txSetAlign(txLEFT, txTOP);
    txSetColor(black, brown);
    txPutString(topics[page], 125, 40);

    /* A backslash separates pages in GUIDE.GBT. */
    cursor = guide;
    for (i = 0; i < page; i++) {
        do {
            cursor++;
        } while (*cursor != '\\');
    }
    if (*cursor == '\\')
        cursor++;

    txSetFont(fonts[1]);
    txSetAlign(txLEFT, txTOP);
    txSetColor(black, brown);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(120, 70, 345, 197);
    x = 0;
    y = 0;
    line = cursor;
    while (*line != '\\') {
        /* Terminate each line only while GX draws it. */
        while (*++cursor != '\n')
            ;
        *cursor = 0;
        txWrapString(line, &x, &y);
        *cursor = '\n';
        cursor++;
        line = cursor;
    }
    grDisplayMouse(grSHOW);
    txSetViewPort(left, top, right, bottom);

    if (page == 0)
        SetButton(previousPage, 4, panel);
    else
        SetButton(previousPage, 2, panel);
    if (page == topicCount - 1)
        SetButton(nextPage, 5, panel);
    else
        SetButton(nextPage, 6, panel);
    ShowDialog(panel);
    return 0;
}

int OpenGuide(struct Dialog **panel, int landmark)
{
    struct ArchiveEntry entry;
    /* Initial topic for each landmark along the trail. */
    int topic[] = { 32, 36, 6, 25, 12, 26, 33, 53, 23, 31, 52, 24, 51,
                    22, 29, 27, 16, 60 };

    gxFindFile(&archive, "GUIDE.GBT", &entry, gxFIRST);
    guide = AllocateMemory(entry.size + 1);
    gxLibBuffer(&archive, "GUIDE.GBT", 0L, entry.size, guide);
    page = topic[landmark];
    ShowGuide(panel);
    return 0;
}

/* Paint the book before placing the page controls over it. */
int ShowGuide(struct Dialog **panel)
{
    grDisplayMouse(grHIDE);
    ShowImage("GUIDE.PCC", 116, 32);
    *panel = LoadDialog("GUIDE.CTR");
    DrawGuide(*panel);
    grDisplayMouse(grSHOW);
    return 0;
}

int CloseGuide(struct Dialog *panel)
{
    CloseDialog(panel);
    FreeMemory(guide);
    return 0;
}
