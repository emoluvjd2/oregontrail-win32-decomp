/* Palette cycling, frame strips and transparent moving sprites. */
#include <stdlib.h>
/* Call the 16-bit atoi function. Borland otherwise substitutes atol. */
#undef atoi
#include <string.h>
#include "screen.h"
#include "otalloc.h"
#include "anim.h"

enum { RED_COMPONENT, GREEN_COMPONENT, BLUE_COMPONENT };

/* Rotate an inclusive range of palette entries one step at a time.
   The millisecond timer restarts after the video palette is updated. */
int CyclePalette(long *start, int interval, int first, int last, int direction)
{
    int i, steps, red, green, blue;

    steps = last - first - 1;
    if (gxElapsedTime(*start) > interval) {
        if (direction == 1) {
            red = palette256[last][RED_COMPONENT];
            green = palette256[last][GREEN_COMPONENT];
            blue = palette256[last][BLUE_COMPONENT];
            for (i = steps; i >= 0; i--) {
                palette256[first + i + 1][RED_COMPONENT] = palette256[first + i][RED_COMPONENT];
                palette256[first + i + 1][GREEN_COMPONENT] = palette256[first + i][GREEN_COMPONENT];
                palette256[first + i + 1][BLUE_COMPONENT] = palette256[first + i][BLUE_COMPONENT];
            }
            palette256[first][RED_COMPONENT] = red;
            palette256[first][GREEN_COMPONENT] = green;
            palette256[first][BLUE_COMPONENT] = blue;
        } else {
            red = palette256[first][RED_COMPONENT];
            green = palette256[first][GREEN_COMPONENT];
            blue = palette256[first][BLUE_COMPONENT];
            for (i = 0; i <= steps; i++) {
                palette256[first + i][RED_COMPONENT] = palette256[first + i + 1][RED_COMPONENT];
                palette256[first + i][GREEN_COMPONENT] = palette256[first + i + 1][GREEN_COMPONENT];
                palette256[first + i][BLUE_COMPONENT] = palette256[first + i + 1][BLUE_COMPONENT];
            }
            palette256[last][RED_COMPONENT] = red;
            palette256[last][GREEN_COMPONENT] = green;
            palette256[last][BLUE_COMPONENT] = blue;
        }
        gxSetDisplayPalette(palette256);
        *start = gxGetTime();
    }
    return 0;
}

/* Leave the frame counter one past the end so the caller can tell
   when an animation has finished. Wrap on the next draw. */
int DrawFrame(struct Animation *item)
{
    int left, top, right, bottom, width, frame;

    left = item->x;
    top = item->y;
    right = item->x + item->width - 1;
    bottom = item->y + item->height - 1;
    width = item->width;
    if (item->frame > item->lastFrame) {
        frame = 0;
        item->frame = 0;
    } else
        frame = item->frame;
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(item->image, frame * width, item->sourceY,
                   left, top, right, bottom, gxSET);
    grDisplayMouse(grSHOW);
    item->frame++;
    return 0;
}

/* Redrawing a moving sprite also touches any other sprite in its
   destination rectangle. Collect those sprites before restoring the
   old backgrounds, then draw them back in layer order. */
int DrawSprites(struct Sprite **items, int number, int count)
{
    int left, top, right, bottom;
    int i, j, saved;
    int *order;

    order = AllocateMemory(count * sizeof(int));
    for (i = 0; i < count; i++)
        order[i] = -1;
    left = items[number]->x;
    top = items[number]->y;
    right = items[number]->x + items[number]->width - 1;
    bottom = items[number]->y + items[number]->height - 1;
    if (items[number]->frame > items[number]->lastFrame)
        items[number]->frame = 0;

    for (i = 0; i < count; i++) {
        if (items[i]->active == 1 &&
            items[i]->x + items[i]->width - 1 >= left && items[i]->x <= right &&
            items[i]->y + items[i]->height - 1 >= top && items[i]->y <= bottom)
            order[i] = items[i]->number;
    }
    grDisplayMouse(grHIDE);
    for (i = 0; i < count; i++) {
        if (order[i] > -1)
            gxPutImage(items[i]->background, 0, items[i]->oldX, items[i]->oldY, gxSET);
    }
    gxGetImage(items[number]->background, left, top, right, bottom, 0);

    /* The game saves the first entry once per pass, even if several
       later entries exchange places with it during that pass. */
    for (i = 0; i < count - 1; i++) {
        saved = order[i];
        for (j = 1; j < count - i; j++) {
            if (order[i] == -1) {
                order[i] = order[i + j];
                order[i + j] = saved;
            } else if (order[i + j] > -1 &&
                       items[order[i]]->layer > items[order[i + j]]->layer) {
                order[i] = order[i + j];
                order[i + j] = saved;
            }
        }
    }
    for (i = 0; i < count; i++) {
        if (order[i] > -1)
            fxPutImage(items[order[i]]->sprites[items[order[i]]->frame],
                        items[order[i]]->x, items[order[i]]->y, 0);
    }
    grDisplayMouse(grSHOW);
    items[number]->oldX = left;
    items[number]->oldY = top;
    FreeMemory(order);
    return 0;
}

/* The first line of a moving sprite file names the shared picture.
   Each following record describes one horizontal strip of frames. */
int LoadSprites(char *name, struct Sprite **items)
{
    int i, j, count;
    char *data;
    struct GXImage *sheet;
    char *picture;
    struct ArchiveEntry entry;

    gxFindFile(&archive, name, &entry, gxFIRST);
    data = AllocateMemory(entry.size + 1);
    data[entry.size] = 0;
    gxLibBuffer(&archive, name, 0L, entry.size, data);
    picture = strtok(data, "\n\r");
    LoadImage(&sheet, picture);
    count = atoi(strtok(NULL, "\n\r"));
    for (i = 0; i < count; i++) {
        items[i] = AllocateMemory(sizeof(struct Sprite));
        items[i]->x = atoi(strtok(NULL, ","));
        items[i]->y = atoi(strtok(NULL, "\n\r"));
        items[i]->oldX = items[i]->x;
        items[i]->oldY = items[i]->y;
        items[i]->width = atoi(strtok(NULL, ","));
        items[i]->height = atoi(strtok(NULL, "\n\r"));
        items[i]->number = i;
        items[i]->sourceY = atoi(strtok(NULL, "\n\r"));
        items[i]->lastDraw = 0;
        items[i]->interval = atoi(strtok(NULL, "\n\r"));
        items[i]->lastMove = 0;
        items[i]->moveInterval = atoi(strtok(NULL, "\n\r"));
        items[i]->frame = 0;
        items[i]->lastFrame = atoi(strtok(NULL, "\n\r"));
        items[i]->layer = atoi(strtok(NULL, "\n\r"));
        items[i]->active = 0;

        /* Crop the sheet into individual images, then create the GX
           sprite for each frame. Frame numbers start at zero. */
        items[i]->images = AllocateMemory((items[i]->lastFrame + 1) * sizeof *items[i]->images);
        items[i]->sprites = AllocateMemory((items[i]->lastFrame + 1) * sizeof *items[i]->sprites);
        for (j = 0; j <= items[i]->lastFrame; j++) {
            items[i]->images[j] = AllocateMemory(sizeof(struct GXImage));
            items[i]->sprites[j] = AllocateMemory(sizeof(struct FXImage));
            gxCreateVirtual(gxCMM, items[i]->images[j], gxGetDisplay(),
                          items[i]->width, items[i]->height);
            gxVirtualVirtual(sheet, items[i]->width * j, items[i]->sourceY,
                        items[i]->width * j + items[i]->width - 1,
                        items[i]->sourceY + items[i]->height - 1,
                        items[i]->images[j], 0, 0, gxSET);
            fxCreateImage(items[i]->sprites[j], items[i]->images[j], gxCMM);
        }

        /* Save the initial background before the first frame appears. */
        grDisplayMouse(grHIDE);
        items[i]->background = AllocateMemory(sizeof(struct GXImage));
        gxCreateVirtual(gxCMM, items[i]->background, gxGetDisplay(),
                      items[i]->width, items[i]->height);
        gxGetImage(items[i]->background, items[i]->x, items[i]->y,
                   items[i]->x + items[i]->width - 1,
                   items[i]->y + items[i]->height - 1, 0);
        grDisplayMouse(grSHOW);
    }
    gxDestroyVirtual(sheet);
    FreeMemory(sheet);
    FreeMemory(data);
    return count;
}

/* Release the GX records before returning their backing storage. */
int FreeSprites(struct Sprite **items, int count)
{
    int i, j;

    for (i = 0; i < count; i++) {
        for (j = 0; j <= items[i]->lastFrame; j++) {
            fxDestroyImage(items[i]->sprites[j]);
            gxDestroyVirtual(items[i]->images[j]);
            FreeMemory(items[i]->images[j]);
            FreeMemory(items[i]->sprites[j]);
        }
        FreeMemory(items[i]->images);
        FreeMemory(items[i]->sprites);
        gxDestroyVirtual(items[i]->background);
        FreeMemory(items[i]->background);
        FreeMemory(items[i]);
    }
    return 0;
}

/* Stationary animations share a sheet supplied by the caller, so each
   record needs only the row and size of its frames. */
int LoadAnimations(char *name, struct Animation **items, struct GXImage *image)
{
    int i, count;
    char *data;
    struct ArchiveEntry entry;

    gxFindFile(&archive, name, &entry, gxFIRST);
    data = AllocateMemory(entry.size + 1);
    data[entry.size] = 0;
    gxLibBuffer(&archive, name, 0L, entry.size, data);
    count = atoi(strtok(data, "\n\r"));
    for (i = 0; i < count; i++) {
        items[i] = AllocateMemory(sizeof(struct Animation));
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
        items[i]->active = 0;
        items[i]->image = image;
    }
    FreeMemory(data);
    return count;
}

int FreeAnimations(struct Animation **items, int count)
{
    int i;

    for (i = 0; i < count; i++)
        FreeMemory(items[i]);
    return 0;
}
