/* Steer the raft on the Columbia River. The cliffs and the little map
   advance on timers independent of the raft and the three rocks. */
#include <stdlib.h>
#include <ottext.h>
#include "anim.h"
#include "dialog.h"
#include "game.h"
#include "otalloc.h"
#include "screen.h"
#include "sound.h"

enum { RAFT, FIRST_ROCK, MIDDLE_ROCK, LAST_ROCK, MARKER, SPRITES };
enum { ROCKS = 3, COURSES = 12, CLIFFS = 2 };
enum { TURN_RIGHT, STRAIGHT, TURN_LEFT, CRASH_RIGHT = 3, CRASH_LEFT = 5 };
enum { RIVER_LEFT = 80, RIVER_RIGHT = 460, STEER_STEP = 8 };
enum { ROCK_TOP = 55, ROCK_BOTTOM = 350, PERSPECTIVE = 100 };
enum { LAST_ROCK_STEP = 50, LANDING = 57, TRACK_END = 68 };
enum { CURRENT_DELAY = 120, FIRST_BLUE = 113, LAST_BLUE = 121 };
enum { INSTRUCTIONS = 1, LAUNCH = 2 };
enum { CRASH_RATE = 9000 };
enum { REPORT_X = 85, REPORT_TOP = 360, REPORT_BOTTOM = 418, COLUMN = 110 };

static struct Sample crash;

int RaftRiver(struct Game *game);
int ClearLosses(void);
int SteerRaft(struct Sprite **items, struct Game *game);
int MoveCliffs(struct Animation **cliffs);
int MoveRocks(struct Sprite **items, long *delay, long *start, long maxDelay,
              int *course, struct Game *game, int progress);
int MoveMarker(struct Sprite **items, int *point, int *progress);
int CheckCrash(struct Sprite **items, struct Game *game);

int RaftRiver(struct Game *game)
{
    int choice = 0, i;
    long bytes, cycle;
    int point = 0;
    long maxDelay = 7500;
    int course[ROCKS];
    int progress = 0;
    int spriteCount, cliffCount;
    int survived = 1;
    void *sample, *music;
    struct GXImage *sheet;
    struct Animation *cliffs[CLIFFS];
    struct Dialog *panel;
    long delay[ROCKS], start[ROCKS];
    struct Input input;
    struct ArchiveEntry entry;
    struct Sprite *items[SPRITES];

    grSetMouseStyle(grCTIME, white);
    /* Cleanup assumes the archive has both files whenever their
       respective drivers are installed. */
    if (CheckIn() && !gxFindFile(&archive, "CRASH.SND", &entry, gxFIRST)) {
        sample = AllocateMemory(entry.size + 10);
        bytes = gxLibBuffer(&archive, "CRASH.SND", 0L, entry.size, sample);
        crash.data = sample;
        crash.length = bytes;
        crash.rate = CRASH_RATE;
        MassageAudio(&crash);
    }
    if (CheckMidiIn() && !(bytes = gxFindFile(&archive, "DEATH.XMI", &entry, gxFIRST))) {
        music = AllocateMemory(entry.size);
        bytes = gxLibBuffer(&archive, "DEATH.XMI", 0L, entry.size, music);
        RegisterXmidi(music, bytes);
    }
    /* Mask out the background color of the sprite sheet for this mode. */
    if (screenDepth == 8)
        fxSetKeyColor(RIVER_KEY_256);
    else
        fxSetKeyColor(RIVER_KEY_16);
    grDisplayMouse(grHIDE);
    ShowImage("RAFTING.PCC", 31, 31);
    grDisplayMouse(grSHOW);
    panel = LoadDialog("RAFTING.CTR");
    ShowDialog(panel);
    grSetMouseStyle(grCARROW, white);
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    do {
        if (!grGetEvent(&input)) {
            choice = DialogChoice(&input, panel);
            if (choice == INSTRUCTIONS) {
                grSetMouseStyle(grCTIME, white);
                CloseDialog(panel);
                grSetEventMask(grENOEVENTS);
                panel = LoadDialog("RAFTINFO.CTR");
                grSetMouseStyle(grCARROW, white);
                RunDialog(panel);
                grSetMouseStyle(grCTIME, white);
                CloseDialog(panel);
                grSetEventMask(grENOEVENTS);
                grDisplayMouse(grHIDE);
                ShowImage("RAFTING.PCC", 31, 31);
                grDisplayMouse(grSHOW);
                panel = LoadDialog("RAFTING.CTR");
                ShowDialog(panel);
                grSetEventMask(PRESS_EVENTS);
                grClearEvents();
                grSetMouseStyle(grCARROW, white);
            }
        }
    } while (choice != LAUNCH);
    grSetMouseStyle(grCTIME, white);
    grSetEventMask(grENOEVENTS);
    CloseDialog(panel);
    ClearLosses();
    txSetFont(fonts[1]);
    txSetColor(colors[BLACK], colors[BROWN]);
    spriteCount = LoadSprites("RAFTING.ANI", items);
    LoadImage(&sheet, "CLIFFS.PCC");
    cliffCount = LoadAnimations("CLIFFS.ANI", cliffs, sheet);
    gxBeginTimer(gxLOWRES);

    /* With more rain the game allows a longer wait between rocks. */
    if (game->rain > 200)
        maxDelay = 12500;
    else if (game->rain > 100)
        maxDelay = 10000;
    else if (game->rain > 50)
        maxDelay = 7500;
    else
        maxDelay = 5000;
    cycle = gxGetTime();
    for (i = 0; i < ROCKS; i++) {
        delay[i] = gxGetRandom(maxDelay);
        start[i] = gxGetTime();
    }
    items[MARKER]->active = 1;
    DrawSprites(items, MARKER, SPRITES);
    items[RAFT]->active = 1;
    items[RAFT]->frame = STRAIGHT;
    DrawSprites(items, RAFT, SPRITES);
    grSetMouseStyle(grCARROW, white);

    /* Sample the mouse between updates so a slow drawing operation
       doesn't keep the player from steering. */
    do {
        SteerRaft(items, game);
        if (screenDepth == 8)
            CyclePalette(&cycle, CURRENT_DELAY, FIRST_BLUE, LAST_BLUE, 0);
        SteerRaft(items, game);
        MoveCliffs(cliffs);
        SteerRaft(items, game);
        MoveRocks(items, delay, start, maxDelay, course, game, progress);
        SteerRaft(items, game);
        MoveMarker(items, &point, &progress);
        SteerRaft(items, game);
    } while (progress < LANDING && game->condition[0] != DEAD);
    if (game->condition[0] == DEAD)
        survived = 0;
    if (CheckIn())
        FreeMemory(sample);
    if (CheckMidiIn())
        FreeMemory(music);
    FreeSprites(items, spriteCount);
    FreeAnimations(cliffs, cliffCount);
    gxDestroyVirtual(sheet);
    FreeMemory(sheet);
    return survived;
}

/* The mouse need only move beyond a side of the raft to turn it.
   For this sprite lastDraw records whether to restore the straight frame. */
int SteerRaft(struct Sprite **items, struct Game *game)
{
    int x, y;
    long now = gxGetTime();

    if (items[RAFT]->lastMove + items[RAFT]->moveInterval <= now) {
        grGetMousePos(&x, &y);
        if (items[RAFT]->x < RIVER_RIGHT - items[RAFT]->width &&
            items[RAFT]->x + items[RAFT]->width - 1 < x) {
            items[RAFT]->x = items[RAFT]->x + STEER_STEP;
            CheckCrash(items, game);
            items[RAFT]->frame = TURN_RIGHT;
            if (game->condition[0] != DEAD)
                DrawSprites(items, RAFT, SPRITES);
            items[RAFT]->lastMove = now;
            items[RAFT]->lastDraw = 1;
        } else if (items[RAFT]->x > RIVER_LEFT && items[RAFT]->x > x) {
            items[RAFT]->x = items[RAFT]->x - STEER_STEP;
            CheckCrash(items, game);
            items[RAFT]->frame = TURN_LEFT;
            if (game->condition[0] != DEAD)
                DrawSprites(items, RAFT, SPRITES);
            items[RAFT]->lastMove = now;
            items[RAFT]->lastDraw = 1;
        } else if (items[RAFT]->lastDraw == 1) {
            items[RAFT]->frame = STRAIGHT;
            if (game->condition[0] != DEAD)
                DrawSprites(items, RAFT, SPRITES);
            items[RAFT]->lastDraw = 0;
        }
    }
    return 0;
}

/* Each section of the bank advances on its own animation timer. */
int MoveCliffs(struct Animation **cliffs)
{
    int i;
    long now = gxGetTime();

    for (i = 0; i < CLIFFS; i++) {
        if (cliffs[i]->lastDraw + cliffs[i]->interval <= now) {
            DrawFrame(cliffs[i]);
            cliffs[i]->lastDraw = now;
        }
    }
    return 0;
}

int RockBlocked(struct Sprite **items, int rock);

/* A rock accelerates and grows as it travels toward the player.
   Each course supplies x at the top and at the bottom of the river. */
int MoveRocks(struct Sprite **items, long *delay, long *start, long maxDelay,
              int *course, struct Game *game, int progress)
{
    int i;
    long now, slope, intercept;
    long first[COURSES] = { OT_ROCK_START };
    long last[COURSES] = { OT_ROCK_END };

    now = gxGetTime();
    for (i = FIRST_ROCK; i <= LAST_ROCK; i++) {
        if (items[i]->active == 1) {
            if (items[i]->lastMove + items[i]->moveInterval <= now) {
                if (items[i]->y < 70) {
                    items[i]->y = items[i]->y + 3;
                    items[i]->frame = 6;
                } else if (items[i]->y < 90) {
                    items[i]->y = items[i]->y + 4;
                    items[i]->frame = 5;
                } else if (items[i]->y < 110) {
                    items[i]->y = items[i]->y + 5;
                    items[i]->frame = 4;
                } else if (items[i]->y < 125) {
                    items[i]->y = items[i]->y + 6;
                    items[i]->frame = 3;
                } else if (items[i]->y < 135) {
                    items[i]->y = items[i]->y + 7;
                    items[i]->frame = 2;
                } else if (items[i]->y < 145) {
                    items[i]->y = items[i]->y + 7;
                    items[i]->frame = 1;
                } else {
                    items[i]->y = items[i]->y + 7;
                    items[i]->frame = 0;
                }
                if (items[RAFT]->y + items[RAFT]->height - 26 < items[i]->y)
                    items[i]->layer = 2;
                else
                    items[i]->layer = 0;

                /* Solve the course line for x. The original multiplies
                   the screen y coordinate in 16-bit arithmetic. */
                slope = (ROCK_TOP - ROCK_BOTTOM) * PERSPECTIVE /
                        (last[course[i - 1]] - first[course[i - 1]]);
                intercept = -ROCK_TOP * PERSPECTIVE - first[course[i - 1]] * slope;
                items[i]->x = (-items[i]->y * PERSPECTIVE - intercept) / slope;
                if (items[i]->x < 54)
                    items[i]->x = 54;
                if (items[i]->x > 418)
                    items[i]->x = 418;

                if (CheckCrash(items, game) <= 0) {
                    if (items[i]->y + items[i]->height - 1 > ROCK_BOTTOM) {
                        grDisplayMouse(grHIDE);
                        gxPutImage(items[i]->background, 0, items[i]->oldX,
                                   items[i]->oldY, gxSET);
                        grDisplayMouse(grSHOW);
                        items[i]->y = ROCK_TOP;
                        items[i]->active = 0;
                        start[i - 1] = gxGetTime();
                        delay[i - 1] = gxGetRandom(maxDelay);
                    } else
                        DrawSprites(items, i, SPRITES);
                }
                items[i]->lastMove = now;
            }
        } else if (progress < LAST_ROCK_STEP &&
                   gxElapsedTime(start[i - 1]) > delay[i - 1] &&
                   !RockBlocked(items, i)) {
            items[i]->active = 1;
            course[i - 1] = gxGetRandom(COURSES - 1);
            items[i]->x = first[course[i - 1]];
        }
    }
    return 0;
}

/* Allow five pixels between rocks at the top of the river. */
#define BLOCKED_BY(a, b) \
    (items[a]->y + items[a]->height - 1 >= items[b]->y - 5 && \
     items[b]->active == 1)

/* Wait until both other rocks have cleared the starting area. */
int RockBlocked(struct Sprite **items, int rock)
{
    int blocked = 0;

    if (rock == FIRST_ROCK) {
        if (BLOCKED_BY(FIRST_ROCK, MIDDLE_ROCK) || BLOCKED_BY(FIRST_ROCK, LAST_ROCK))
            blocked = 1;
    } else if (rock == MIDDLE_ROCK) {
        if (BLOCKED_BY(MIDDLE_ROCK, FIRST_ROCK) || BLOCKED_BY(MIDDLE_ROCK, LAST_ROCK))
            blocked = 1;
    } else {
        if (BLOCKED_BY(LAST_ROCK, FIRST_ROCK) || BLOCKED_BY(LAST_ROCK, MIDDLE_ROCK))
            blocked = 1;
    }
    return blocked;
}

/* On the course map, each step rises six pixels. The table supplies
   the sideways movement needed to follow the bends in the river. */
int MoveMarker(struct Sprite **items, int *point, int *progress)
{
    long now;
    int path[60] = { OT_RAFT_PATH };

    now = gxGetTime();
    if (items[MARKER]->lastMove + items[MARKER]->moveInterval <= now) {
        items[MARKER]->y = items[MARKER]->y - 6;
        items[MARKER]->x = path[*point];
        (*point)++;
        if (items[MARKER]->y > TRACK_END)
            DrawSprites(items, MARKER, SPRITES);
        else {
            items[MARKER]->y = TRACK_END;
            DrawSprites(items, MARKER, SPRITES);
        }
        items[MARKER]->lastMove = now;
        *progress = *progress + 1;
    }
    return 0;
}

int RaftLosses(struct Game *game);

/* Successive strips of the raft get wider away from its bow. */
#define ROCK_BOTTOM_Y (rockY + rockHeight - 1)
#define OVERLAP(inset) \
    (rockX + rockWidth - 1 >= x + (inset) && \
     x + width - 1 - (inset) >= rockX)

int CheckCrash(struct Sprite **items, struct Game *game)
{
    int i, done = 0, hit = 0;
    int rockX, rockY, x, y;
    int rockWidth, rockHeight, width, height;
    long cycle;
    struct Input input;

    if (game->condition[0] == DEAD)
        return 0;
    x = items[RAFT]->x;
    y = items[RAFT]->y;
    width = items[RAFT]->width;
    height = items[RAFT]->height;
    for (i = FIRST_ROCK; i <= LAST_ROCK; i++) {
        rockX = items[i]->x;
        rockY = items[i]->y;
        rockWidth = items[i]->width;
        rockHeight = items[i]->height;
        if (ROCK_BOTTOM_Y >= y + 10 && y + height - 10 >= rockY &&
            (ROCK_BOTTOM_Y >= y + 20 || OVERLAP(30)) &&
            (ROCK_BOTTOM_Y >= y + 30 || OVERLAP(20)) &&
            (ROCK_BOTTOM_Y >= y + 35 || OVERLAP(15)) &&
            (y + height - 21 <= rockY || OVERLAP(10)) &&
            y + height - 21 > rockY) {
            /* The original uses both heights when deciding which
               side of the raft was hit. */
            if (rockX + rockHeight / 2 < x + height / 2)
                items[RAFT]->frame = CRASH_LEFT;
            else
                items[RAFT]->frame = CRASH_RIGHT;
            grDisplayMouse(grHIDE);
            gxPutImage(items[i]->background, 0, items[i]->oldX,
                       items[i]->oldY, gxSET);
            gxPutImage(items[RAFT]->background, 0, items[RAFT]->oldX,
                       items[RAFT]->oldY, gxSET);
            DrawSprites(items, i, SPRITES);
            DrawSprites(items, RAFT, SPRITES);
            cycle = gxGetTime();
            if (CheckIn()) {
                if (soundEnabled) {
                    DigPlay2(&crash);
                    while (SoundStatus()) {
                        if (screenDepth == 8)
                            CyclePalette(&cycle, CURRENT_DELAY, FIRST_BLUE, LAST_BLUE, 0);
                    }
                }
                StopSound();
            }
            grDisplayMouse(grSHOW);

            /* A click or key during the funeral music already counts
               as acknowledging the loss report. */
            if (!RaftLosses(game)) {
                cycle = gxGetTime();
                grClearEvents();
                grSetEventMask(PRESS_EVENTS);
                do {
                    if (screenDepth == 8)
                        CyclePalette(&cycle, CURRENT_DELAY, FIRST_BLUE, LAST_BLUE, 0);
                    if (!grGetEvent(&input))
                        done = 1;
                } while (!done);
                grClearEvents();
                grSetEventMask(grENOEVENTS);
            }

            if (game->condition[0] != DEAD) {
                grDisplayMouse(grHIDE);
                gxPutImage(items[i]->background, 0, items[i]->oldX,
                           items[i]->oldY, gxSET);
                gxPutImage(items[RAFT]->background, 0, items[RAFT]->oldX,
                           items[RAFT]->oldY, gxSET);
                gxGetImage(items[i]->background, 0, 0, items[i]->width - 1,
                           items[i]->height - 1, 0);
                grDisplayMouse(grSHOW);
                items[i]->oldX = 0;
                items[i]->oldY = 0;
                items[i]->y = ROCK_TOP;
                items[i]->active = 0;
                items[RAFT]->frame = STRAIGHT;
                DrawSprites(items, RAFT, SPRITES);
            }
            hit = 1;
            ClearLosses();
        }
    }
    return hit;
}

/* Each column of the loss report starts at the same height. */
#define NEXT_COLUMN() \
    { \
        if (y > REPORT_BOTTOM) { \
            y = REPORT_TOP; \
            x = x + COLUMN; \
        } \
    }

/* The original repeats this loop for each supply. A loss shortens
   the loop since the condition checks the remaining stock. */
#define LOSE(field, chance, label) \
    { \
        before = game->field; \
        for (i = 0; game->field > i; i++) { \
            if (game->field && gxGetRandom(100) < (chance)) \
                game->field--; \
        } \
        if (game->field < before) { \
            nothing = 0; \
            before = before - game->field; \
            itoa(before, number, 10); \
            txPutString(number, x, y); \
            nextX = x + txStrWidth(number); \
            txPutString(label, nextX, y); \
            y = y + txChrHeight() + 2; \
        } \
        NEXT_COLUMN(); \
    }

int RaftLosses(struct Game *game)
{
    int before, i, x = REPORT_X, y = REPORT_TOP, nextX;
    char number[6];
    int nothing = 1, drowned = 0, done = 0;
    long cycle;
    struct Input input;

    grDisplayMouse(grHIDE);
    txPutString(OT_RAFT_LOST, x, y);
    y = y + txChrHeight() + 2;
    LOSE(wheels, 50, OT_RAFT_WHEELS);
    LOSE(tongues, 50, OT_RAFT_TONGUES);
    LOSE(axles, 50, OT_RAFT_AXLES);
    LOSE(food, 50, OT_RAFT_FOOD);
    LOSE(clothing, 50, OT_RAFT_CLOTHES);
    LOSE(bullets, 50, OT_RAFT_BULLETS);
    LOSE(oxen, 40, OT_RAFT_OXEN);

    for (i = 1; i < PARTY_SIZE; i++) {
        if (game->condition[i] != DEAD && gxGetRandom(100) < 40) {
            nothing = 0;
            game->condition[i] = DEAD;
            txPutString(game->name[i], x, y);
            nextX = x + txStrWidth(game->name[i]);
            txPutString(OT_RAFT_DROWNED, nextX, y);
            y = y + txChrHeight() + 2;
            NEXT_COLUMN();
            drowned = 1;
        }
    }

    /* The leader can lose the raft only if traveling alone. */
    for (i = 1; i < PARTY_SIZE; i++)
        if (game->condition[i] != DEAD)
            break;
    if (i == PARTY_SIZE && game->condition[0] != DEAD && gxGetRandom(100) < 40) {
        game->condition[0] = DEAD;
        NEXT_COLUMN();
        txPutString(OT_RAFT_SUNK, x, y);
        nothing = 0;
    }
    if (nothing == 1)
        txPutString(OT_RAFT_NOTHING, x, y);
    grDisplayMouse(grSHOW);

    if (drowned && CheckMidiIn()) {
        cycle = gxGetTime();
        if (musicEnabled)
            PlaySequence(0);
        grClearEvents();
        grSetEventMask(PRESS_EVENTS);
        while (!done && SequenceStatus() == SEQ_PLAYING) {
            if (screenDepth == 8)
                CyclePalette(&cycle, CURRENT_DELAY, FIRST_BLUE, LAST_BLUE, 0);
            if (!grGetEvent(&input))
                done = 1;
        }
        MidiStop();
        grClearEvents();
        grSetEventMask(grENOEVENTS);
    }
    return done;
}

int ClearLosses(void)
{
    grSetFillStyle(grFSOLID, brown, grOPAQUE);
    grDisplayMouse(grHIDE);
    grDrawRect(80, 359, 457, 427, grFILL);
    grDisplayMouse(grSHOW);
    return 0;
}
