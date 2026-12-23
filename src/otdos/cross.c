/* Crossings use two measurements. Depth is in half feet, while the
   strength of the current depends on the river and recent rainfall. */
#include <ottext.h>
#include "game.h"
#include "screen.h"
#include "anim.h"
#include "sound.h"
#include "otalloc.h"

enum { TIPPED, STUCK, SANK, SUPPLIES_WET, SAFE };
enum { DEEP_WATER = 5, SINK_DEPTH = 6, SPLASH_RATE = 9000 };

int CrossRiver(struct Game *game, int method, int depth);
int AnimateCrossing(int method, int result);

int CrossingLosses(struct Game *game, struct Game *lost, int depth, int method);
int LoseSupplies(struct Game *game, struct Game *lost, int chance);
int LoseOxen(struct Game *game, struct Game *lost, int chance);
int DrownTravelers(struct Game *game, struct Game *lost, int chance);

/* Decide the outcome before the animation. Fording through two and a
   half feet of water soaks the supplies. Any deeper sinks the wagon. */
int CrossRiver(struct Game *game, int method, int depth)
{
    int result = SAFE, current;

    switch (game->landmark) {
    case KANSAS_RIVER:
        current = (game->rain + 300) / 100;
        break;
    case BIG_BLUE_RIVER:
        current = (game->rain + 200) / 100;
        break;
    case GREEN_RIVER:
        current = (game->rain + 500) / 100;
        break;
    case SNAKE_RIVER:
        current = (game->rain + 700) / 100;
        break;
    default:
        break;
    }
    /* Depth is in half feet. The current sets the chance of tipping
       for both the caulked wagon and the ferry. */
    switch (method) {
    case FORD:
        if (depth < DEEP_WATER) {
            if ((game->landmark == GREEN_RIVER || game->landmark == SNAKE_RIVER) &&
                gxGetRandom(100) < 16)
                result = TIPPED;
            else if (gxGetRandom(100) < 40)
                result = STUCK;
        } else if (depth < SINK_DEPTH)
            result = SUPPLIES_WET;
        else
            result = SANK;
        break;
    case CAULK:
        if (depth >= DEEP_WATER && gxGetRandom(100) < current * 5)
            result = TIPPED;
        break;
    case FERRY:
        if (depth >= DEEP_WATER) {
            if ((current > 10 && gxGetRandom(100) < 10) ||
                (current > 5 && current <= 10 && gxGetRandom(100) < 5))
                result = TIPPED;
        }
        break;
    case HIRE_GUIDE:
        if (depth < DEEP_WATER) {
            if ((game->landmark == GREEN_RIVER || game->landmark == SNAKE_RIVER) &&
                gxGetRandom(1000) < 32)
                result = TIPPED;
            else if (gxGetRandom(100) < 8)
                result = STUCK;
        } else if (gxGetRandom(100) < current)
            result = TIPPED;
        break;
    default:
        result = SAFE;
    }
    AnimateCrossing(method, result);
    return result;
}

/* The caller supplies a cleared loss record when a wagon tips or sinks.
   Each test modifies the party and records the losses for the warning. */
int CrossingLosses(struct Game *game, struct Game *lost, int depth, int method)
{
    int current;

    switch (game->landmark) {
    case KANSAS_RIVER:
        current = (game->rain + 300) / 100;
        break;
    case BIG_BLUE_RIVER:
        current = (game->rain + 200) / 100;
        break;
    case GREEN_RIVER:
        current = (game->rain + 500) / 100;
        break;
    case SNAKE_RIVER:
        current = (game->rain + 700) / 100;
        break;
    default:
        break;
    }
    switch (method) {
    case FORD:
        if (depth <= DEEP_WATER)
            LoseSupplies(game, lost, gxGetRandom(30) + 10);
        else {
            LoseOxen(game, lost, depth * 5 - 10);
            DrownTravelers(game, lost, depth * 5 - 25);
        }
        break;
    case CAULK:
        LoseSupplies(game, lost, (current + 10) / 4);
        if (depth > 6)
            DrownTravelers(game, lost, (depth * 4 - 24) / 3);
        break;
    case FERRY:
        LoseSupplies(game, lost, 80);
        LoseOxen(game, lost, 50);
        DrownTravelers(game, lost, 20);
        break;
    }
    return 0;
}

/* Check the leader only if no companions remain alive. */
int DrownTravelers(struct Game *game, struct Game *lost, int chance)
{
    int i, survivors;

    for (i = 1; i < PARTY_SIZE; i++) {
        if (game->condition[i] != DEAD && gxGetRandom(100) < chance) {
            game->condition[i] = DEAD;
            lost->condition[i] = DEAD;
        }
    }
    survivors = 0;
    for (i = 1; i < PARTY_SIZE; i++)
        if (game->condition[i] != DEAD)
            survivors++;
    if (!survivors && game->condition[0] != DEAD && gxGetRandom(100) < chance) {
        game->condition[0] = DEAD;
        lost->condition[0] = DEAD;
    }
    return 0;
}

int LoseOxen(struct Game *game, struct Game *lost, int chance)
{
    if (game->oxen && gxGetRandom(100) < chance) {
        lost->oxen = gxGetRandom(game->oxen) + 1;
        game->oxen -= lost->oxen;
    }
    return 0;
}

/* Each kind of cargo gets a separate roll, then a second roll for the
   quantity. Skip absent items without advancing the random sequence. */
int LoseSupplies(struct Game *game, struct Game *lost, int chance)
{
    if (game->food && gxGetRandom(100) < chance) {
        lost->food = gxGetRandom(game->food) + 1;
        game->food -= lost->food;
    }
    if (game->wheels && gxGetRandom(100) < chance) {
        lost->wheels = gxGetRandom(game->wheels) + 1;
        game->wheels -= lost->wheels;
    }
    if (game->tongues && gxGetRandom(100) < chance) {
        lost->tongues = gxGetRandom(game->tongues) + 1;
        game->tongues -= lost->tongues;
    }
    if (game->axles && gxGetRandom(100) < chance) {
        lost->axles = gxGetRandom(game->axles) + 1;
        game->axles -= lost->axles;
    }
    if (game->clothing && gxGetRandom(100) < chance) {
        lost->clothing = gxGetRandom(game->clothing) + 1;
        game->clothing -= lost->clothing;
    }
    if (game->bullets && gxGetRandom(100) < chance) {
        lost->bullets = gxGetRandom(game->bullets) + 1;
        game->bullets -= lost->bullets;
    }
    return 0;
}

/* The scene is assembled in memory. Each moving piece has a copy of
   the picture under it for erasing the previous frame. */
#define SAVE_BACKGROUND(item, image) \
    gxVirtualVirtual(image, (item)->x, (item)->y, \
                (item)->x + (item)->width - 1, (item)->y + (item)->height - 1, \
                (item)->background, 0, 0, gxSET)
#define RESTORE_BACKGROUND(item, image) \
    gxVirtualVirtual((item)->background, 0, 0, (item)->width - 1, (item)->height - 1, \
                image, (item)->oldX, (item)->oldY, gxSET)

/* Rotate the water colors in 256-color mode, including during pauses. */
#define CYCLE_WATER(timer) do { \
    if (screenDepth == 8) \
        CyclePalette(&(timer), 120, 113, 121, 0); \
} while (0)

enum { SCENE_X = 116, SCENE_Y = 32 };
enum { FAR_BANK, NEAR_BANK };

int DrawCrossing(struct Sprite **items, int number, int count, struct GXImage *image);

int AnimateCrossing(int method, int result)
{
    struct Sprite *banks[2], *wagon[1];
    int bankCount, wagonCount, debrisCount;
    struct GXImage *image;
    long cycle, start;
    int done, i, bytes;
    struct Sprite *debris[4];
    struct Sample splash;
    struct ArchiveEntry entry;

    grDisplayMouse(grHIDE);
    LoadImage(&image, "XING.PCC");
    grSetColor(colors[BLACK]);
    grDrawLine(116, 187, 377, 187);
    grDrawLine(116, 189, 377, 189);
    grSetColor(colors[RED]);
    grDrawLine(116, 188, 377, 188);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(116, 190, 377, 232, grFILL);
    txSetFont(fonts[2]);
    txSetAlign(txCENTER, txTOP);
    txSetColor(colors[BLACK], colors[BROWN]);
    txPutString(OT_CROSSING_TITLE, 246, 205);
    txSetAlign(txLEFT, txTOP);
    if (screenDepth == 8)
        fxSetKeyColor(RIVER_KEY_256);
    else
        fxSetKeyColor(RIVER_KEY_16);

    bankCount = LoadSprites("BANKS.ANI", banks);
    if (method == FORD)
        wagonCount = LoadSprites("METHOD3.ANI", wagon);
    else if (method == CAULK || method == HIRE_GUIDE)
        wagonCount = LoadSprites("METHOD1.ANI", wagon);
    else
        wagonCount = LoadSprites("METHOD2.ANI", wagon);

    banks[FAR_BANK]->active = 1;
    banks[FAR_BANK]->frame = 2;
    banks[NEAR_BANK]->active = 1;
    SAVE_BACKGROUND(banks[FAR_BANK], image);
    SAVE_BACKGROUND(banks[NEAR_BANK], image);
    DrawCrossing(banks, NEAR_BANK, bankCount, image);
    gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
    wagon[0]->active = 1;
    SAVE_BACKGROUND(wagon[0], image);
    DrawCrossing(wagon, 0, wagonCount, image);
    gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);

    /* Move out from shore. The fording wagon sinks lower into the
       water as its wheels leave the bank. */
    cycle = gxGetTime();
    start = gxGetTime();   /* Reset again before the midstream pause. */
    done = 0;
    do {
        CYCLE_WATER(cycle);
        if (gxElapsedTime(wagon[0]->lastDraw) > wagon[0]->interval) {
            wagon[0]->lastDraw = gxGetTime();
            wagon[0]->x -= 3;
            wagon[0]->y -= 2;
            DrawCrossing(wagon, 0, wagonCount, image);
            gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
        }
        if (method == FORD) {
            if (wagon[0]->y < 47)
                wagon[0]->frame = 3;
            else if (wagon[0]->y < 51)
                wagon[0]->frame = 2;
            else if (wagon[0]->y < 55)
                wagon[0]->frame = 1;
        }
        if (wagon[0]->y <= 43)
            done = 1;
    } while (!done);

    /* The near bank recedes for two frames, then disappears. */
    done = 0;
    do {
        CYCLE_WATER(cycle);
        if (gxElapsedTime(banks[NEAR_BANK]->lastDraw) > banks[NEAR_BANK]->interval) {
            banks[NEAR_BANK]->lastDraw = gxGetTime();
            banks[NEAR_BANK]->frame++;
            DrawCrossing(banks, NEAR_BANK, bankCount, image);
            DrawCrossing(wagon, 0, wagonCount, image);
            gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
        }
        if (banks[NEAR_BANK]->frame == 2)
            done = 1;
    } while (!done);
    done = 0;
    do {
        CYCLE_WATER(cycle);
        if (gxElapsedTime(banks[NEAR_BANK]->lastDraw) > banks[NEAR_BANK]->interval) {
            RESTORE_BACKGROUND(banks[NEAR_BANK], image);
            DrawCrossing(wagon, 0, wagonCount, image);
            gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
            done = 1;
        }
    } while (!done);
    start = gxGetTime();
    do {
        CYCLE_WATER(cycle);
    } while (gxElapsedTime(start) < 1000);

    if (result == TIPPED || result == SANK) {
        /* Play the rest of the wagon's frames and erase the last one. */
        FreeSprites(banks, bankCount);
        done = 0;
        do {
            CYCLE_WATER(cycle);
            if (gxElapsedTime(wagon[0]->lastDraw) > wagon[0]->interval) {
                wagon[0]->lastDraw = gxGetTime();
                wagon[0]->frame++;
                DrawCrossing(wagon, 0, wagonCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
            }
            if (wagon[0]->frame == wagon[0]->lastFrame)
                done = 1;
        } while (!done);
        done = 0;
        do {
            CYCLE_WATER(cycle);
            if (gxElapsedTime(wagon[0]->lastDraw) > wagon[0]->interval) {
                wagon[0]->lastDraw = gxGetTime();
                RESTORE_BACKGROUND(wagon[0], image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
                done = 1;
            }
        } while (!done);

        if (CheckIn() && !gxFindFile(&archive, "XING.SND", &entry, gxFIRST)) {
            splash.data = AllocateMemory(entry.size + 10);
            bytes = gxLibBuffer(&archive, "XING.SND", 0L, entry.size, splash.data);
            splash.length = bytes;
            splash.rate = SPLASH_RATE;
            MassageAudio(&splash);
            if (soundEnabled) {
                DigPlay2(&splash);
                do {
                    CYCLE_WATER(cycle);
                } while (SoundStatus());
                StopSound();
            }
            FreeMemory(splash.data);
        }

        /* The four pieces drift apart. The first piece sets the pace
           and determines when to finish this sequence. */
        debrisCount = LoadSprites("SUNK.ANI", debris);
        for (i = 0; i < 4; i++) {
            debris[i]->active = 1;
            SAVE_BACKGROUND(debris[i], image);
        }
        done = 0;
        do {
            CYCLE_WATER(cycle);
            if (gxElapsedTime(debris[0]->lastDraw) > debris[0]->interval) {
                debris[0]->lastDraw = gxGetTime();
                debris[0]->x -= 4;
                debris[0]->y -= 2;
                debris[1]->x += 3;
                debris[1]->y--;
                debris[2]->x -= 3;
                debris[2]->y++;
                debris[3]->x += 4;
                debris[3]->y++;
                DrawCrossing(debris, 0, debrisCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
                DrawCrossing(debris, 1, debrisCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
                DrawCrossing(debris, 2, debrisCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
                DrawCrossing(debris, 3, debrisCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
            }
            if (debris[0]->x <= 60)
                done = 1;
        } while (!done);
        FreeSprites(debris, debrisCount);
    } else {
        /* Pause in midstream. Run the far bank's frames backwards to
           bring it closer, then drive the wagon out of the water. */
        start = gxGetTime();
        do {
            CYCLE_WATER(cycle);
        } while (gxElapsedTime(start) < 3000);
        done = 0;
        banks[FAR_BANK]->lastDraw = gxGetTime();
        DrawCrossing(banks, FAR_BANK, bankCount, image);
        DrawCrossing(wagon, 0, wagonCount, image);
        gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
        do {
            CYCLE_WATER(cycle);
            if (gxElapsedTime(banks[FAR_BANK]->lastDraw) > banks[FAR_BANK]->interval) {
                banks[FAR_BANK]->lastDraw = gxGetTime();
                banks[FAR_BANK]->frame--;
                DrawCrossing(banks, FAR_BANK, bankCount, image);
                DrawCrossing(wagon, 0, wagonCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
            }
            if (!banks[FAR_BANK]->frame)
                done = 1;
        } while (!done);
        done = 0;
        do {
            CYCLE_WATER(cycle);
            if (gxElapsedTime(wagon[0]->lastDraw) > wagon[0]->interval) {
                wagon[0]->lastDraw = gxGetTime();
                wagon[0]->x -= 4;
                wagon[0]->y -= 2;
                DrawCrossing(wagon, 0, wagonCount, image);
                gxPutImage(image, 0, SCENE_X, SCENE_Y, gxSET);
            }
            if (method == FORD) {
                if (wagon[0]->y < 23)
                    wagon[0]->frame = 0;
                else if (wagon[0]->y < 28)
                    wagon[0]->frame = 1;
                else if (wagon[0]->y < 35)
                    wagon[0]->frame = 2;
            }
            if (wagon[0]->y <= 18)
                done = 1;
        } while (!done);
        FreeSprites(banks, bankCount);
    }
    start = gxGetTime();
    do {
        CYCLE_WATER(cycle);
    } while (gxElapsedTime(start) < 1000);
    FreeSprites(wagon, wagonCount);
    gxDestroyVirtual(image);
    FreeMemory(image);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Repeat the layer ordering from DrawSprites on the off-screen river
   image. Only sprites overlapping the new rectangle need repainting. */
int DrawCrossing(struct Sprite **items, int number, int count, struct GXImage *image)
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
    for (i = 0; i < count; i++) {
        if (order[i] > -1)
            RESTORE_BACKGROUND(items[i], image);
    }
    gxVirtualVirtual(image, left, top, right, bottom, items[number]->background,
                0, 0, gxSET);

    /* As in DrawSprites, saved retains its value for the entire pass. */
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
            fxImageVirtual(items[order[i]]->sprites[items[order[i]]->frame],
                            image, items[order[i]]->x, items[order[i]]->y);
    }
    items[number]->oldX = left;
    items[number]->oldY = top;
    FreeMemory(order);
    return 0;
}
