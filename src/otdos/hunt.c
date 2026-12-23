/* Hunting takes place on a field below the skyline. Scenery, animals
   and a single bullet share one list in drawing order. */
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "otalloc.h"
#include "screen.h"
#include "sound.h"
#include "hunt.h"

enum { MAX_ITEMS = 20, LAST_ITEM = MAX_ITEMS - 1, MAX_ANIMALS = 5 };
enum { EMPTY, STILL, RUNNING, FALLING, BULLET = 6 };
enum { BUFFALO, DEER, RABBIT, SQUIRREL, ELK, BEAR, PRONGHORN, SPECIES };
enum { FIELD_LEFT = 52, FIELD_TOP = 137, FIELD_RIGHT = 584, FIELD_BOTTOM = 337 };
enum { STRAIGHT_UP, LEFT_SHALLOW, LEFT_STEEP, RIGHT_STEEP, RIGHT_SHALLOW };
enum { BULLET_RADIUS = 2, BULLET_SIZE = 2 * BULLET_RADIUS + 1,
       BULLET_CENTER = BULLET_SIZE / 2 };
enum { SHOT_SCALE = 1000, SHOT_LAYER = 32000 };
enum { MASK_256 = 7, MASK_16 = 1, SHOT_RATE = 9000 };

enum { SHOTS = 20, ANIMAL_DELAY = 250, SIGHT_CURSOR = grCUSER };
enum { RESET_FIELD = 1, END_HUNT = 2 };
enum { ROCK, TREE, FIRST_ANIMAL, SHOT = 6, SHEETS };
enum { CHOICES = 4, PINE = SPECIES, LEAF, STONE, PLANTS };
enum { FIELD_WIDTH = FIELD_RIGHT - FIELD_LEFT, FIELD_HEIGHT = FIELD_BOTTOM - FIELD_TOP };
enum { BUFFER_SIZE = 121 };
enum { FIELD_COLOR = LIGHTGREEN, BORDER_COLOR = BROWN };
enum { SAMPLE_SUPPORT = 1 };
enum { GUN_X = 317, GUN_Y = 339 };
#if defined(CD) || defined(DEMO)
enum { STEPS_PER_TICK = 2 };
#else
enum { STEPS_PER_TICK = 3 };
#endif

struct HuntSheet {
    struct GXImage *image;
    int height, width, lastFrame, animal;
};

static struct Sample gun, click, hit;
static int haveSamples;
static struct GXImage *buffer;
static int meat, shotSteps;

void LoadHuntSheets(struct HuntSheet **sheets, int month, int snow, int region);
int ResetField(struct HuntItem **items, struct HuntSheet **sheets, int region);
int MoveAnimals(struct HuntItem **items);
int AddAnimal(struct HuntItem **items, struct HuntSheet **sheets, int region,
              long distance, long lastHunt);
int Shoot(struct HuntItem **items, struct HuntSheet **sheets, int x, int y, int *shots);

void DrawHuntItem(struct GXImage *image, struct HuntItem *item, int left, int top,
                  int height, int width);
int InsertHuntItem(struct HuntItem **items, int layer);
int DrawHuntArea(int index, struct HuntItem **items);
int RemoveHuntItem(struct HuntItem **items, int index);
int AnimalChance(int *chance, int animal, int region, long distance, long lastHunt);
int MoveBullet(struct HuntItem **items);
int CheckHit(struct HuntItem **items);

/* The caller supplies the number of seconds from Options. It also
   converts the next landmark to a zero-based hunting region. */
int Hunt(int *bullets, int month, int weather, int snow, long lastHunt,
         long distance, int region, int seconds)
{
    struct Dialog *panel;
    int choice;  /* The original first assigns this when an input event arrives. */
    long start, duration;
    int shots = SHOTS;
    long check;
    int i, bytes;
    struct HuntSheet *sheets[SHEETS];
    struct HuntItem *items[MAX_ITEMS];
    struct ArchiveEntry entry;
    struct Input input;
    int mask[16] = { OT_SIGHT_MASK };
    int sight[16] = { OT_SIGHT_IMAGE };

    /* The caller passes the day's weather. Only snow affects the art. */
    (void)weather;
    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, colors[BORDER_COLOR], grOPAQUE);
    grDrawRect(32, 32, 606, 447, grFILL);
    if (region < 5)
        ShowImage("PLAIN.PCC", 51, 51);
    else
        ShowImage("MOUNTAIN.PCC", 51, 51);

    if (CheckIn()) {
        if ((AudioCapabilities() & SAMPLE_SUPPORT) == SAMPLE_SUPPORT) {
            haveSamples = 1;
            if (!gxFindFile(&archive, "GUNSHOT.SND", &entry, gxFIRST)) {
                gun.data = AllocateMemory(entry.size + 10);
                bytes = gxLibBuffer(&archive, "GUNSHOT.SND", 0L, entry.size, gun.data);
                gun.length = bytes;
                gun.rate = SHOT_RATE;
                MassageAudio(&gun);
            }
            if (!gxFindFile(&archive, "HITCRITT.SND", &entry, gxFIRST)) {
                hit.data = AllocateMemory(entry.size + 10);
                bytes = gxLibBuffer(&archive, "HITCRITT.SND", 0L, entry.size, hit.data);
                hit.length = bytes;
                hit.rate = SHOT_RATE;
                MassageAudio(&hit);
            }
            if (!gxFindFile(&archive, "GUNCLICK.SND", &entry, gxFIRST)) {
                click.data = AllocateMemory(entry.size + 10);
                bytes = gxLibBuffer(&archive, "GUNCLICK.SND", 0L, entry.size, click.data);
                click.length = bytes;
                click.rate = SHOT_RATE;
                MassageAudio(&click);
            }
        }
    } else
        haveSamples = 0;

    grSetMouseMask(SIGHT_CURSOR, 7, 7, sight, mask);
    grSetMouseStyle(SIGHT_CURSOR, colors[BLACK]);
    for (i = 0; i < MAX_ITEMS; i++)
        items[i] = AllocateMemory(sizeof(struct HuntItem));
    for (i = 0; i < SHEETS; i++)
        sheets[i] = AllocateMemory(sizeof(struct HuntSheet));
    LoadHuntSheets(sheets, month, snow, region);
    buffer = AllocateMemory(sizeof(struct GXImage));
    gxCreateVirtual(gxCMM, buffer, gxGetDisplay(), BUFFER_SIZE, BUFFER_SIZE);
    panel = LoadDialog("HUNT.CTR");
    ShowDialog(panel);
    grDisplayMouse(grSHOW);
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    duration = seconds * 1000L;
    start = gxGetTime();
    meat = 0;

    /* Set aside up to twenty bullets, then give back any left over. */
    if (*bullets < SHOTS)
        shots = *bullets;
    *bullets -= shots;
    ResetField(items, sheets, region);
    check = gxGetTime();
    do {
        MoveAnimals(items);
        if (gxElapsedTime(check) > ANIMAL_DELAY) {
            AddAnimal(items, sheets, region, distance, lastHunt);
            check = gxGetTime();
        }
        if (!grGetEvent(&input)) {
            choice = DialogChoice(&input, panel);
            if (choice == RESET_FIELD)
                ResetField(items, sheets, region);
            else if (choice != END_HUNT &&
                     ((input.mask & grERPRESS) || (input.mask & grELPRESS)))
                Shoot(items, sheets, input.curx, input.cury, &shots);
        }
    } while (choice != END_HUNT && gxElapsedTime(start) < duration);

    grDisplayMouse(grHIDE);
    if (CheckIn() && haveSamples)
        StopSound();
    for (i = 0; i < MAX_ITEMS; i++)
        FreeMemory(items[i]);
    for (i = 0; i < SHEETS; i++) {
        gxDestroyVirtual(sheets[i]->image);
        FreeMemory(sheets[i]->image);
        FreeMemory(sheets[i]);
    }
    if (CheckIn() && haveSamples) {
        FreeMemory(gun.data);
        FreeMemory(hit.data);
        FreeMemory(click.data);
    }
    gxDestroyVirtual(buffer);
    FreeMemory(buffer);
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    grSetMouseStyle(grCARROW, colors[WHITE]);
    grSetFillStyle(grFSOLID, colors[BORDER_COLOR], grOPAQUE);
    grDrawRect(32, 32, 606, 447, grFILL);
    grDisplayMouse(grSHOW);
    *bullets += shots;
    return meat;
}

/* The rock and vegetation vary with the season. Pick four different
   animal sheets from the species available in this region. */
void LoadHuntSheets(struct HuntSheet **sheets, int month, int snow, int region)
{
    char *extension;
    int count, i, animal, duplicate;
    int selected[CHOICES];
    char name[16];
    struct PcxHeader header;
    char *species[SPECIES] = {
        "BUFFALO", "DEER", "RABBIT", "SQUIR", "ELK", "BEAR", "PRONG"
    };
    /* Animals come first, then pine, deciduous tree, rocks and plants. */
    int height[] = { 38, 51, 23, 19, 50, 26, 43, 91, 103, 33, 25 };
    int width[] = { 58, 61, 37, 39, 58, 52, 52, 55, 82, 91, 41 };
    int frames[] = { 5, 4, 4, 4, 4, 9, 4, 2, 2, 2, 2 };

    if (screenDepth == 8)
        extension = ".256";
    else
        extension = ".16";
    if (snow)
        strcpy(name, "ROCKWIN");
    else
        strcpy(name, "ROCKSUM");
    strcat(name, extension);
    sheets[ROCK]->image = AllocateMemory(sizeof(struct GXImage));
    pcxGetLibHeader(&archive, name, &header);
    /* Store each frame as one byte per pixel. The sprite routines
       handle conversion to the current screen format when drawing. */
    gxCreateVirtual(gxCMM, sheets[ROCK]->image, gxVGA_13,
                  header.right - header.left + 1, header.bottom - header.top + 1);
    pcxLibVirtual(&archive, name, sheets[ROCK]->image, 0, 0);
    sheets[ROCK]->lastFrame = frames[STONE];
    sheets[ROCK]->height = height[STONE];
    sheets[ROCK]->width = width[STONE];

    if (region > 5) {
        strcpy(name, "PINE");
        if (snow)
            strcat(name, "WIN");
        else
            strcat(name, "SUM");
        sheets[TREE]->lastFrame = frames[PINE];
        sheets[TREE]->height = height[PINE];
        sheets[TREE]->width = width[PINE];
    } else {
        strcpy(name, "LEAF");
        if (month < 3 || month > 8)
            strcat(name, "WINT");
        else if (month >= 3 && month <= 4)
            strcat(name, "SPRI");
        else if (month >= 5 && month <= 7)
            strcat(name, "SUM");
        else if (month == 8)
            strcat(name, "FALL");
        sheets[TREE]->lastFrame = frames[LEAF];
        sheets[TREE]->height = height[LEAF];
        sheets[TREE]->width = width[LEAF];
    }
    if (region == 4) {
        strcpy(name, "PLANTS");
        sheets[TREE]->lastFrame = frames[PLANTS];
        sheets[TREE]->height = height[PLANTS];
        sheets[TREE]->width = width[PLANTS];
    }
    strcat(name, extension);
    sheets[TREE]->image = AllocateMemory(sizeof(struct GXImage));
    pcxGetLibHeader(&archive, name, &header);
    gxCreateVirtual(gxCMM, sheets[TREE]->image, gxVGA_13,
                  header.right - header.left + 1, header.bottom - header.top + 1);
    pcxLibVirtual(&archive, name, sheets[TREE]->image, 0, 0);

    for (i = 0; i < CHOICES; i++)
        selected[i] = -1;
    count = 0;
    do {
        animal = gxGetRandom(SPECIES);
        duplicate = 0;
        for (i = 0; i < count; i++)
            if (selected[i] == animal)
                duplicate = 1;
        if (!duplicate) {
            if (animal == BEAR && month < 10 && month > 3 && region > 6)
                selected[count++] = animal;
            if (animal == ELK && region >= 4)
                selected[count++] = animal;
            if (animal == PRONGHORN && region > 2 && region < 13)
                selected[count++] = animal;
            if (animal != BEAR && animal != ELK && animal != PRONGHORN)
                selected[count++] = animal;
        }
    } while (count < CHOICES);

    for (count = 0; count < CHOICES; count++) {
        strcpy(name, species[selected[count]]);
        strcat(name, extension);
        sheets[count + FIRST_ANIMAL]->image = AllocateMemory(sizeof(struct GXImage));
        pcxGetLibHeader(&archive, name, &header);
        gxCreateVirtual(gxCMM, sheets[count + FIRST_ANIMAL]->image, gxVGA_13,
                      header.right - header.left + 1, header.bottom - header.top + 1);
        pcxLibVirtual(&archive, name, sheets[count + FIRST_ANIMAL]->image, 0, 0);
        sheets[count + FIRST_ANIMAL]->lastFrame = frames[selected[count]];
        sheets[count + FIRST_ANIMAL]->height = height[selected[count]];
        sheets[count + FIRST_ANIMAL]->width = width[selected[count]];
        sheets[count + FIRST_ANIMAL]->animal = selected[count];
    }

    /* Draw the shot in a five-pixel square. CheckHit tests the pixel
       under the center of that square when the bullet arrives. */
    sheets[SHOT]->image = AllocateMemory(sizeof(struct GXImage));
    gxCreateVirtual(gxCMM, sheets[SHOT]->image, gxVGA_13, BULLET_SIZE, BULLET_SIZE);
    grSetActiveVirtual(sheets[SHOT]->image);
    grSetVirtual(gxTRUE);
    if (screenDepth == 8)
        gxClearVirtual(sheets[SHOT]->image, MASK_256);
    else
        gxClearVirtual(sheets[SHOT]->image, MASK_16);
    grSetFillStyle(grFSOLID, colors[BLACK], grOPAQUE);
    grDrawCircle(BULLET_CENTER, BULLET_CENTER, BULLET_RADIUS, grFILL);
    grSetVirtual(gxFALSE);
    sheets[SHOT]->height = BULLET_SIZE;
    sheets[SHOT]->width = BULLET_SIZE;
}

/* Copy the visible part of a hunting sprite into the redraw area.
   The source sheet always has one byte per pixel. The background
   color index changes with the selected graphics mode. */

#if defined(CD)
/* Only the CD delegates clipping and drawing to a separate overlay. */
void DrawHuntItem(struct GXImage *image, struct HuntItem *item,
                  int left, int top, int height, int width)
{
    if (screenDepth == 8)
        CopyHunt256(image, item, item->x - left, item->y - top,
                    height, width, MASK_256);
    else
        CopyHunt16(image, item, item->x - left, item->y - top,
                   height, width, MASK_16);
}
#else

/* Each scan line has four planes in 16-color mode. Write just the
   bit for this column in each plane, starting with the low color bit. */
#define WRITE_COLOR() \
    { \
        bit = 7 - (x & 7); \
        mask = ~(1 << bit); \
        index = (x >> 3) + row; \
        value = pixels[index] & mask; \
        value |= ((color & 1) << bit); \
        pixels[index] = value; \
        color >>= 1; \
        plane = image->stride; \
        value = (pixels + index)[plane] & mask; \
        value |= ((color & 1) << bit); \
        (pixels + index)[plane] = value; \
        color >>= 1; \
        plane <<= 1; \
        value = (pixels + index)[plane] & mask; \
        value |= ((color & 1) << bit); \
        (pixels + index)[plane] = value; \
        color >>= 1; \
        plane += image->stride; \
        value = (pixels + index)[plane] & mask; \
        value |= (color << bit); \
        (pixels + index)[plane] = value; \
    }

void DrawHuntItem(struct GXImage *image, struct HuntItem *item,
                  int left, int top, int height, int width)
{
    int x1, y1, x2, y2, sourceX, sourceY;
    int x, y, line, plane, index, bit;
    long row, offset;
    unsigned char value, color, mask;
    unsigned char *pixels, *source;

    x1 = item->x <= left ? 0 : item->x - left;
    y1 = item->y <= top ? 0 : item->y - top;
    x2 = item->x + item->width >= left + width ? width : item->x + item->width - left - 1;
    y2 = item->y + item->height >= top + height ? height : item->y + item->height - top - 1;
    sourceX = item->x < left ? left - item->x : 0;
    sourceY = item->y < top ? top - item->y : 0;
    pixels = image->pixels;
    source = item->image->pixels;

    /* A left-facing sprite reads the selected frame backwards.
       The four loops have different inclusive and exclusive x limits
       in the original diskette and demo releases. */
    if (screenDepth == 8) {
        if (item->direction == LEFT) {
            sourceX = (item->frame + 1) * item->width - sourceX - 1;
            line = sourceY;
            for (y = y1; y <= y2; y++) {
                row = y * image->stride;
                offset = line++ * item->image->stride + sourceX;
                for (x = x1; x <= x2; x++) {
                    color = source[offset--];
                    if (color != MASK_256)
                        (pixels + row)[x] = color;
                }
            }
        } else {
            sourceX += item->frame * item->width;
            line = sourceY;
            for (y = y1; y <= y2; y++) {
                row = y * image->stride;
                offset = line++ * item->image->stride + sourceX;
                for (x = x1; x < x2; x++) {
                    color = source[offset++];
                    if (color != MASK_256)
                        (pixels + row)[x] = color;
                }
            }
        }
    } else {
        if (item->direction == LEFT) {
            sourceX = (item->frame + 1) * item->width - sourceX - 1;
            line = sourceY;
            for (y = y1; y <= y2; y++) {
                row = y * image->stride * 4;
                offset = line++ * item->image->stride + sourceX;
                for (x = x1; x < x2; x++) {
                    color = source[offset--];
                    if (color != MASK_16)
                        WRITE_COLOR();
                }
            }
        } else {
            sourceX += item->frame * item->width;
            line = sourceY;
            for (y = y1; y <= y2; y++) {
                row = y * image->stride * 4;
                offset = line++ * item->image->stride + sourceX;
                for (x = x1; x <= x2; x++) {
                    color = source[offset++];
                    if (color != MASK_16)
                        WRITE_COLOR();
                }
            }
        }
    }
}
#undef WRITE_COLOR
#endif

/* Start a fresh field without reloading any graphics or changing the
   time left to hunt. Larger layer numbers place items in front. */
int ResetField(struct HuntItem **items, struct HuntSheet **sheets, int region)
{
    int i, rocks, trees = 2;
    int y, index;

    grSetFillStyle(grFSOLID, colors[FIELD_COLOR], grOPAQUE);
    grDrawRect(FIELD_LEFT, FIELD_TOP, FIELD_RIGHT, FIELD_BOTTOM, grFILL);
    for (i = 0; i < MAX_ITEMS; i++)
        items[i]->kind = EMPTY;
    if (region == 5 || (region > 6 && region < 11) || region > 14 || region < 2)
        trees = 5;
    if (region == 4)
        trees = 4;
    trees = gxGetRandom(trees) + 1;
    rocks = gxGetRandom(3);

    for (i = 0; i < trees; i++) {
        y = gxGetRandom(FIELD_HEIGHT - sheets[TREE]->height) + FIELD_TOP;
        index = InsertHuntItem(items, y + sheets[TREE]->height);
        items[index]->x = gxGetRandom(FIELD_WIDTH) + FIELD_LEFT;
        items[index]->y = y;
        items[index]->frame = gxGetRandom(sheets[TREE]->lastFrame);
        items[index]->image = sheets[TREE]->image;
        items[index]->kind = STILL;
        items[index]->direction = gxGetRandom(2) + 1;
        items[index]->width = sheets[TREE]->width;
        items[index]->height = sheets[TREE]->height;
    }
    for (i = 0; i < rocks; i++) {
        y = gxGetRandom(FIELD_HEIGHT - sheets[ROCK]->height) + FIELD_TOP;
        index = InsertHuntItem(items, y + sheets[ROCK]->height - 7);
        items[index]->x = gxGetRandom(FIELD_WIDTH) + FIELD_LEFT;
        items[index]->y = y;
        items[index]->frame = gxGetRandom(sheets[ROCK]->lastFrame);
        items[index]->image = sheets[ROCK]->image;
        items[index]->kind = STILL;
        items[index]->direction = gxGetRandom(2) + 1;
        items[index]->width = sheets[ROCK]->width;
        items[index]->height = sheets[ROCK]->height;
    }
    for (i = 0; items[i]->kind != EMPTY; i++)
        DrawHuntArea(i, items);
    return 0;
}

/* Keep a spare slot for a shot and terminate the list with an empty
   item. Reuse the last record rather than allocating another one. */
int InsertHuntItem(struct HuntItem **items, int layer)
{
    int animals = 0, i, j;
    struct HuntItem *item;

    for (i = 0; items[i]->kind != EMPTY; i++)
        if (items[i]->kind == RUNNING)
            animals++;
    if ((i > MAX_ITEMS - 3 || animals > MAX_ANIMALS - 1) && layer != SHOT_LAYER)
        return -1;
    for (i = 0; items[i]->kind != EMPTY && items[i]->layer < layer; i++)
        ;
    item = items[LAST_ITEM];
    for (j = LAST_ITEM; j > i; j--)
        items[j] = items[j - 1];
    items[i] = item;
    items[i]->layer = layer;
    return i;
}

/* Keep the active list in drawing order. Reuse the vacated record
   for a later animal or shot instead of freeing it during play. */
int RemoveHuntItem(struct HuntItem **items, int index)
{
    struct HuntItem *item;
    int i;

    item = items[index];
    for (i = index; i < LAST_ITEM; i++)
        items[i] = items[i + 1];
    items[i] = item;
    items[i]->kind = EMPTY;
    return 0;
}

/* The diskette includes sprites touching the left or top edge. The CD
   and demo skip them unless at least one pixel extends past that edge. */
#if defined(CD) || defined(DEMO)
#define OVERLAPS(item, left, top, right, bottom) \
    ((item)->x + (item)->width > (left) && (item)->x <= (right) && \
     (item)->y + (item)->height > (top) && (item)->y <= (bottom))
#else
#define OVERLAPS(item, left, top, right, bottom) \
    ((item)->x + (item)->width >= (left) && (item)->x <= (right) && \
     (item)->y + (item)->height >= (top) && (item)->y <= (bottom))
#endif

/* Repaint the rectangle spanning the previous and current positions.
   Round the left edge down to a whole byte of planar video memory. */
int DrawHuntArea(int index, struct HuntItem **items)
{
    int i, left, top, right, bottom;

    left = items[index]->x;
    top = items[index]->y;
    right = items[index]->width + left;
    bottom = items[index]->height + top;
    if (items[index]->kind == RUNNING || items[index]->kind == FALLING) {
        if (items[index]->direction == RIGHT)
            left -= items[index]->step;
        else
            right += items[index]->step;
    }
    left -= left % 8;
    if (left < FIELD_LEFT)
        left = FIELD_LEFT;
    if (right > FIELD_RIGHT)
        right = FIELD_RIGHT;
    if (left < right && top < bottom) {
        gxClearVirtual(buffer, colors[FIELD_COLOR]);
        for (i = 0; items[i]->kind != EMPTY; i++) {
            if (OVERLAPS(items[i], left, top, right, bottom))
                DrawHuntItem(buffer, items[i], left, top, bottom - top, right - left);
        }
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(buffer, 0, 0, left, top, right - 1, bottom - 1, gxSET);
        grDisplayMouse(grSHOW);
    }
    return 0;
}

/* Choose a sheet, then make two independent rolls. A passing animal
   starts just outside one edge and crosses the field horizontally. */
int AddAnimal(struct HuntItem **items, struct HuntSheet **sheets, int region,
              long distance, long lastHunt)
{
    int sheet, chance, frequency, y, index;
    int step[SPECIES] = { 10, 20, 20, 20, 15, 10, 20 };
    long interval[SPECIES] = { 250, 100, 75, 75, 175, 200, 90 };

    sheet = gxGetRandom(CHOICES) + FIRST_ANIMAL;
    chance = AnimalChance(&frequency, sheets[sheet]->animal, region, distance, lastHunt);
    if (gxGetRandom(70) >= frequency)
        return 0;
    if (gxGetRandom(80) >= chance)
        return 0;
    if (sheet) {
        y = gxGetRandom(FIELD_HEIGHT - sheets[sheet]->height) + FIELD_TOP;
        index = InsertHuntItem(items, y + sheets[sheet]->height);
        if (index == -1)
            return 0;
        items[index]->direction = gxGetRandom(2) + 1;
        if (items[index]->direction == RIGHT)
            items[index]->x = FIELD_LEFT - sheets[sheet]->width;
        else
            items[index]->x = FIELD_RIGHT;
        items[index]->y = y;
        items[index]->frame = 0;
        items[index]->lastFrame = sheets[sheet]->lastFrame;
        items[index]->animal = sheets[sheet]->animal;
        items[index]->image = sheets[sheet]->image;
        items[index]->kind = RUNNING;
        items[index]->width = sheets[sheet]->width;
        items[index]->height = sheets[sheet]->height;
        items[index]->step = step[sheets[sheet]->animal];
        items[index]->interval = interval[sheets[sheet]->animal];
        items[index]->lastDraw = 0;
        return 1;
    }
    return 0;
}

/* The last two frames on each sheet show the animal falling. Once it
   stops, leave it in the list so it can obscure animals behind it. */
int MoveAnimals(struct HuntItem **items)
{
    int i;
    int turnChance[SPECIES] = { 1, 3, 6, 4, 3, 3, 6 };

    MoveBullet(items);
    for (i = 0; items[i]->kind != EMPTY; i++) {
        if (items[i]->kind == RUNNING &&
            gxElapsedTime(items[i]->lastDraw) >= items[i]->interval) {
            if (gxGetRandom(100) < turnChance[items[i]->animal]) {
                if (items[i]->direction == RIGHT)
                    items[i]->direction = LEFT;
                else
                    items[i]->direction = RIGHT;
            }
            if (items[i]->direction == RIGHT)
                items[i]->x += items[i]->step;
            else
                items[i]->x -= items[i]->step;
            if (items[i]->x < FIELD_LEFT - items[i]->width ||
                items[i]->x > FIELD_RIGHT) {
                DrawHuntArea(i, items);
                RemoveHuntItem(items, i);
            } else {
                items[i]->frame++;
                if (items[i]->frame > items[i]->lastFrame - 2)
                    items[i]->frame = 0;
                DrawHuntArea(i, items);
                items[i]->lastDraw = gxGetTime();
            }
        }
        /* The last two frames show the fall. Leave the animal on the
           ground in its final pose until the field is cleared. */
        if (items[i]->kind == FALLING &&
            gxElapsedTime(items[i]->lastDraw) >= items[i]->interval) {
            items[i]->frame++;
            if (items[i]->frame > items[i]->lastFrame) {
                items[i]->frame--;
                items[i]->kind = STILL;
            } else {
                if (items[i]->direction == RIGHT)
                    items[i]->x += items[i]->step;
                else
                    items[i]->x -= items[i]->step;
                if (items[i]->x < FIELD_LEFT - items[i]->width ||
                    items[i]->x > FIELD_RIGHT) {
                    DrawHuntArea(i, items);
                    RemoveHuntItem(items, i);
                } else {
                    DrawHuntArea(i, items);
                    items[i]->lastDraw = gxGetTime();
                }
            }
        }
        MoveBullet(items);
    }
    return 0;
}

/* A recent hunt overrides the regional chances. Big game becomes
   scarce, while rabbits and squirrels account for more sightings. */
int AnimalChance(int *chance, int animal, int region, long distance, long lastHunt)
{
    int frequency = 0;

    *chance = 40;
    if (animal == RABBIT || animal == SQUIRREL)
        frequency = 20;
    if (animal == DEER) {
        if (region < 10 || region > 14) {
            frequency = 25;
            *chance += 25;
        } else {
            frequency = 10;
            *chance += 10;
        }
    }
    if (animal == BUFFALO) {
        if (region < 7) {
            frequency = 15;
            *chance += 15;
        } else {
            frequency = 8;
            *chance += 8;
        }
    }
    if (animal == PRONGHORN) {
        if (region == 3 || region == 12) {
            frequency = 7;
            *chance += 7;
        } else {
            frequency = 20;
            *chance += 20;
        }
    }
    if (animal == ELK) {
        /* Both upper bounds are tested even though the second is higher. */
        if (region == 4 || (region > 10 && region > 14)) {
            frequency = 8;
            *chance += 8;
        } else {
            frequency = 15;
            *chance += 15;
        }
    }
    if (animal == BEAR) {
        if (region > 12) {
            frequency = 10;
            *chance += 10;
        } else {
            frequency = 5;
            *chance += 5;
        }
    }
    if (distance - lastHunt < 20) {
        *chance = 20;
        frequency = 2;
        if (animal == RABBIT || animal == SQUIRREL)
            frequency = 30;
        if (animal == DEER)
            frequency = 5;
    } else if (distance - lastHunt < 40) {
        *chance = 30;
        frequency = 8;
        if (animal == RABBIT || animal == SQUIRREL)
            frequency = 40;
        if (animal == DEER)
            frequency = 10;
    }
    return frequency;
}

/* Permit one bullet at a time. Split the flight into five directions
   so the longer axis can advance by a fixed step on each update. */
int Shoot(struct HuntItem **items, struct HuntSheet **sheets, int x, int y, int *shots)
{
    int i, index, direction, dx, dy;

    if (!*shots) {
        if (CheckIn() && haveSamples) {
            StopSound();
            if (soundEnabled)
                DigPlay2(&click);
        }
        return 0;
    }
    if (x < FIELD_LEFT || x > FIELD_RIGHT ||
        y + BULLET_SIZE > FIELD_BOTTOM || y + BULLET_SIZE < FIELD_TOP)
        return 0;
    for (i = 0; i < LAST_ITEM && items[i]->kind != EMPTY; i++)
        if (items[i]->kind == BULLET)
            return 0;

    index = InsertHuntItem(items, SHOT_LAYER);
    if (index == -1)
        return 0;
    items[index]->x = GUN_X;
    items[index]->y = GUN_Y;
    items[index]->frame = 0;
    items[index]->image = sheets[SHOT]->image;
    items[index]->kind = BULLET;
    items[index]->width = sheets[SHOT]->width;
    items[index]->height = sheets[SHOT]->height;
    items[index]->step = 10;
    items[index]->interval = 5;
    items[index]->lastDraw = 0;
    items[index]->targetX = x;
    items[index]->targetY = y;
    dx = x - GUN_X;
    dy = y - GUN_Y;
    if (dx == 0)
        direction = STRAIGHT_UP;
    else if (dx > 0) {
        if (-dy < dx)
            direction = RIGHT_SHALLOW;
        else
            direction = RIGHT_STEEP;
    } else {
        if (-dx > -dy)
            direction = LEFT_SHALLOW;
        else
            direction = LEFT_STEEP;
    }
    items[index]->direction = direction;
    if (direction != STRAIGHT_UP) {
        items[index]->slope = (long)dy * SHOT_SCALE / dx;
        /* Truncate to a 16-bit coordinate before finding the intercept. */
        items[index]->intercept = -((int)(items[index]->slope * x / SHOT_SCALE) - y);
    }
    if (CheckIn() && haveSamples) {
        StopSound();
        if (soundEnabled)
            DigPlay2(&gun);
    }
    (*shots)--;
    return 1;
}

/* A timer tick permits a few small moves. Advance along the longer
   axis, then solve for the other coordinate. Test the point the player
   aimed at as soon as the next step would take the shot past it. */
int MoveBullet(struct HuntItem **items)
{
    int i, oldX, oldY, x, y, left, right, top, bottom;
    int bullet = -1;

    for (i = 0; i < LAST_ITEM && items[i]->kind != EMPTY; i++)
        if (items[i]->kind == BULLET)
            bullet = i;
    if (bullet == -1)
        return 0;
    if (gxElapsedTime(items[bullet]->lastDraw) >= items[bullet]->interval) {
        shotSteps = STEPS_PER_TICK;
        items[bullet]->lastDraw = gxGetTime();
    }
    if (!shotSteps)
        return 0;
    x = oldX = items[bullet]->x;
    y = oldY = items[bullet]->y;
    switch (items[bullet]->direction) {
    case STRAIGHT_UP:
        y -= items[bullet]->step;
        if (items[bullet]->targetY > y) {
            CheckHit(items);
            RemoveHuntItem(items, bullet);
            return 1;
        }
        break;
    case LEFT_SHALLOW:
        x -= items[bullet]->step;
        y = items[bullet]->slope * x / SHOT_SCALE + items[bullet]->intercept;
        if (items[bullet]->targetX > x) {
            CheckHit(items);
            RemoveHuntItem(items, bullet);
            return 1;
        }
        break;
    case LEFT_STEEP:
    case RIGHT_STEEP:
        y -= items[bullet]->step;
        x = SHOT_SCALE * (y - items[bullet]->intercept) / items[bullet]->slope;
        if (items[bullet]->targetY > y) {
            CheckHit(items);
            RemoveHuntItem(items, bullet);
            return 1;
        }
        break;
    case RIGHT_SHALLOW:
        x += items[bullet]->step;
        y = items[bullet]->slope * x / SHOT_SCALE + items[bullet]->intercept;
        if (items[bullet]->targetX < x) {
            CheckHit(items);
            RemoveHuntItem(items, bullet);
            return 1;
        }
        break;
    default:
        RemoveHuntItem(items, bullet);
        return 0;
    }
    items[bullet]->x = x;
    items[bullet]->y = y;

    /* Cover both the old and new positions. The square bullet always
       travels upwards. In 16 colors one byte spans eight columns. */
    if (x > oldX) {
        left = oldX;
        right = x + items[bullet]->width;
    } else {
        left = x;
        right = oldX + items[bullet]->width;
    }
    top = y;
    bottom = oldY + items[bullet]->width;
    if (screenDepth == 4)
        left -= left % 8;
    if (left < FIELD_LEFT)
        left = FIELD_LEFT;
    if (right > FIELD_RIGHT)
        right = FIELD_RIGHT;
    if (left < right && top < bottom) {
        gxClearVirtual(buffer, colors[FIELD_COLOR]);
        for (i = 0; items[i]->kind != EMPTY; i++)
            if (OVERLAPS(items[i], left, top, right, bottom))
                DrawHuntItem(buffer, items[i], left, top, bottom - top, right - left);
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(buffer, 0, 0, left, top, right - 1, bottom - 1, gxSET);
        grDisplayMouse(grSHOW);
    }
    shotSteps--;
    return 0;
}

/* Test the center of the aiming square from front to back. Any opaque
   pixel can block a shot, including scenery and fallen animals. */
int CheckHit(struct HuntItem **items)
{
    struct HuntItem *item;
    unsigned char mask;
    int x, y, targetX, targetY;
    int i, bullet, found, column, row;
    int pounds[SPECIES] = { 250, 35, 1, 1, 175, 90, 20 };
    int extra[SPECIES] = { 270, 25, 2, 1, 180, 30, 10 };

    bullet = -1;
    for (i = 0; i < LAST_ITEM && items[i]->kind != EMPTY; i++)
        if (items[i]->kind == BULLET)
            bullet = i;
    if (bullet == -1)
        return -1;
    x = items[bullet]->x;
    y = items[bullet]->y;
    targetX = items[bullet]->targetX;
    targetY = items[bullet]->targetY;
    if (screenDepth == 8)
        mask = MASK_256;
    else
        mask = MASK_16;
    found = 0;
    for (i = bullet - 1; !found && i >= 0 && items[i]->kind != EMPTY; i--) {
        item = items[i];
        if (item->x <= targetX && item->x + item->width > targetX + BULLET_SIZE &&
            item->y <= targetY && item->y + item->height > targetY + BULLET_SIZE) {
            column = targetX - item->x + BULLET_CENTER;
            row = targetY - item->y + BULLET_CENTER;
            if (*(item->image->pixels + column + row * item->image->stride +
                    item->frame * item->width) != mask) {
                if (item->kind == RUNNING) {
                    item->frame = item->lastFrame - 2;
                    item->kind = FALLING;
                    meat += gxGetRandom(extra[item->animal]) + pounds[item->animal];
                    if (CheckIn() && haveSamples) {
                        if (item->animal == RABBIT || item->animal == SQUIRREL)
                            hit.rate = 20000;
                        else
                            hit.rate = SHOT_RATE;
                        StopSound();
                        if (soundEnabled)
                            DigPlay2(&hit);
                    }
                }
                found = 1;
            }
        }
    }

    /* Erase the bullet at its last drawn location, which may be a
       few pixels away from the aiming point. */
    gxClearVirtual(buffer, colors[FIELD_COLOR]);
    for (i = 0; items[i]->kind != EMPTY && items[i]->kind != BULLET; i++)
        if (OVERLAPS(items[i], x, y, x + BULLET_SIZE, y + BULLET_SIZE))
            DrawHuntItem(buffer, items[i], x, y, BULLET_SIZE, BULLET_SIZE);
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(buffer, 0, 0, x, y, x + BULLET_SIZE - 1, y + BULLET_SIZE - 1, gxSET);
    grDisplayMouse(grSHOW);
    return 0;
}
