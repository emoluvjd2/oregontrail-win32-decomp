/* The diskette title screen alternates with the List of Legends.
   The game requests 67 frame slots. The monochrome Imag 9000 resource
   declares 47 frames, and every title sprite uses indices 0 through 46.
   The static artwork on frame zero is a separate sprite. */
#include <Dialogs.h>
#include <SegLoad.h>
#include <Menus.h>
#include <Memory.h>
#include <Events.h>
#include <TextEdit.h>
#include <ToolUtils.h>
#include "items.h"
#include "images.h"

#pragma segment Attract

unsigned long EndingAction(ItemHandle, ItemEvent *);
unsigned long RiverDialog(ItemHandle, ItemEvent *);

enum { maxTitleSprites = 20, frameCount = 67, ticksPerSecond = 60 };
enum { titleDuration = 120 * ticksPerSecond, legendsDuration = 10 * ticksPerSecond };
enum { loadButton = 2, travelButton, exportLog = 4, quitGame = 7 };
enum { fileMenuID = 1001, gameMenuID = 1003, trailFont = 6322 };
enum { titleSheet = 9000, legendsSheet = 9010, colorTitleSheet = 19000,
       colorLegendsSheet = 19010, dialogStyle = 0x010d };
enum { applicationStrings = 3000, noScores = 4, rankNames = 3004,
       pointsPerRank = 3000, lastRank = 2 };

typedef struct {
    Boolean hasColorQuickDraw;
    Boolean color;
    Rect bounds;
    CGrafPtr world;
    GrafPort port;
    GDHandle device;
    short depth;
    short purgeable;
    Handle pixels;
    long size;
    GrafPtr savedPort;
    GDHandle savedDevice;
    short signal;
    SpriteState *first;
    SpriteState *last;
    void (*background)(Rect *);
    void (*signalProc)(short);
} Animator;

SpriteState *CreateSprite(Animator *animator, short scriptID, short index,
                          SpriteFrame *images, SpriteFrame *masks, short count,
                          short transferMode);
void CloseAnimator(Animator *animator);
void DisposeImages(ImageListHandle list);
void SetFrameRange(SpriteState *sprite, short first, short current, short last,
                   void (*frameProc)(SpriteState *));
void ShiftSprite(SpriteState *sprite, short ticks, short dx, short dy);
void ShowSprite(SpriteState *sprite);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);

short GameRandom(short limit);
void QueueAction(ItemAction action);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void ClearDialogKeys(void);
void SetItemAlignment(ItemHandle item, short index, short value);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
short UseItemStyle(ItemHandle item, ItemStyle *style);
Boolean PictureClick(ItemHandle item, short index);
unsigned long DisplayPicture(ItemHandle item, ItemEvent *event);
pascal void NumToString(long number, Str255 text);
void FormatAmount(long value, Str255 text);

void ReadScores(short train);
short ScoreCount(void);
void GetScore(short index, long *score, Str255 name);
void RestoreJourney(void);
void EnterLobby(void);
void CyclePictureColors(void);
void InitLegends(ItemHandle item);
unsigned long TitleDialog(ItemHandle item, ItemEvent *event);
unsigned long TitlePicture(ItemHandle item, ItemEvent *event);

short displayDepth = 1;
GDHandle displayDevice;
TEHandle modelText;
Boolean swapColors, raftPaused;

unsigned char legendParameter[2] = "\p";
unsigned char titleParameter[2] = "\p";
ImageListHandle titleImages;

/* The sprite's kind indexes its timing and repeat counts. A run has
   one or more cycles, followed by a random pause before the next run. */
unsigned char titleCount;
short minimumDelay[maxTitleSprites], delayRange[maxTitleSprites];
unsigned char frameInterval[maxTitleSprites];
short waitTicks[maxTitleSprites], remainingCycles[maxTitleSprites];
signed char direction[maxTitleSprites], cyclesPerRun[maxTitleSprites];
long nextTitleTick;
SpriteFrame *titleFrames;
Animator titleAnimator;

/* StepAnimator calls this routine before incrementing moveTicks.
   It resets that counter to zero at the frame interval. During a pause
   moveDelay is zero and this callback counts down waitTicks instead. */
void LoopTitleFrames(SpriteState *sprite)
{
    short index, frame;

    index = sprite->kind;
    if (waitTicks[index])
        --waitTicks[index];
    else {
        sprite->moveDelay = frameInterval[index];
        if (!sprite->moveTicks) {
            frame = sprite->currentFrame + 1;
            if (frame > sprite->lastFrame) {
                frame = sprite->firstFrame;
                --remainingCycles[index];
            }
            SetFrameRange(sprite, sprite->firstFrame, frame, sprite->lastFrame, LoopTitleFrames);
            if (frame == sprite->firstFrame && !remainingCycles[index]) {
                waitTicks[index] = minimumDelay[index] + GameRandom(delayRange[index]);
                remainingCycles[index] = cyclesPerRun[index];
                sprite->frameDelay = 0;
                sprite->moveDelay = 0;
            }
        }
    }
}

/* Bounce strips reverse without repeating either endpoint. The count
   drops at the far end, but the pause starts after returning home. */
void BounceTitleFrames(SpriteState *sprite)
{
    short index, frame;

    index = sprite->kind;
    if (waitTicks[index])
        --waitTicks[index];
    else {
        sprite->moveDelay = frameInterval[index];
        if (!sprite->moveTicks) {
            frame = sprite->currentFrame + direction[index];
            if (frame > sprite->lastFrame) {
                frame = sprite->lastFrame - 1;
                direction[index] = -1;
                --remainingCycles[index];
            } else if (frame < sprite->firstFrame) {
                frame = sprite->firstFrame + 1;
                direction[index] = 1;
            }
            SetFrameRange(sprite, sprite->firstFrame, frame, sprite->lastFrame, BounceTitleFrames);
            if (frame == sprite->firstFrame && direction[index] == -1 && !remainingCycles[index]) {
                waitTicks[index] = minimumDelay[index] + GameRandom(delayRange[index]);
                remainingCycles[index] = cyclesPerRun[index];
                sprite->frameDelay = 0;
                sprite->moveDelay = 0;
            }
        }
    }
}

/* Stagger the first run using just the random range. Later runs
   also wait the minimum pause. ShiftSprite takes a displacement,
   so subtract the frame's current position from the requested one. */
void AddTitleLoop(short first, short last, short x, short y,
                  short pause, short range, unsigned char interval, short cycles)
{
    SpriteState *sprite;
    short index;

    index = titleCount++;
    minimumDelay[index] = pause;
    delayRange[index] = range;
    cyclesPerRun[index] = cycles;
    remainingCycles[index] = cycles;
    frameInterval[index] = interval;
    waitTicks[index] = GameRandom(range);
    direction[index] = 0;
    sprite = CreateSprite(&titleAnimator, 0, 0, titleFrames, 0, frameCount, 0);
    sprite->kind = index;
    SetFrameRange(sprite, first, first, last, LoopTitleFrames);
    sprite->moveDelay = 0;
    sprite->frameDelay = 0;
    ShiftSprite(sprite, 0, x - sprite->current.position.h, y - sprite->current.position.v);
    ShowSprite(sprite);
}

/* A bouncing strip starts on its first frame, moving forward.
   Its callback reverses direction when it reaches the far end. */
void AddTitleBounce(short first, short last, short x, short y,
                    short pause, short range, unsigned char interval, short cycles)
{
    SpriteState *sprite;
    short index;

    index = titleCount++;
    minimumDelay[index] = pause;
    delayRange[index] = range;
    cyclesPerRun[index] = cycles;
    frameInterval[index] = interval;
    waitTicks[index] = GameRandom(range);
    remainingCycles[index] = cycles;
    direction[index] = 1;
    sprite = CreateSprite(&titleAnimator, 0, 0, titleFrames, 0, frameCount, 0);
    sprite->kind = index;
    SetFrameRange(sprite, first, first, last, BounceTitleFrames);
    sprite->moveDelay = 0;
    sprite->frameDelay = 0;
    ShiftSprite(sprite, 0, x - sprite->current.position.h, y - sprite->current.position.v);
    ShowSprite(sprite);
}

/* DITL 9010 puts Load Game and Travel the Trail at items 2 and 3.
   Clicking elsewhere returns to the title. */
unsigned long LegendsDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            ParamText(legendParameter, 0, 0, 0);
        else {
            ReadScores(0);
            InitLegends(item);
        }
        return DIALOG_RESOURCE(dialogStyle, legendsSheet);
    case tickItem:
        QueueAction(TitleDialog);
        break;
    case clickItem:
        gameMenu = GetMHandle(gameMenuID);
        switch (event->detail.where.h) {
        case loadButton:
            DisableItem(gameMenu, 1);
            RestoreJourney();
            break;
        case travelButton:
            DisableItem(gameMenu, 1);
            EnterLobby();
            break;
        default:
            QueueAction(TitleDialog);
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* Draw each player's rank, name and points, followed by the title in
   STR# 3004. Greenhorn, Adventurer and Trail Guide start at 0, 3000
   and 6000 points respectively. */
unsigned long DrawLegends(ItemHandle item, ItemEvent *event)
{
    long score;
    short count;
    ItemStyle style;
    Str255 text;
    FontInfo font;
    short left, y, spacing, i;

    switch (event->kind) {
    case openItem:
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        UseItemStyle(item, &style);
        GetFontInfo(&font);
        left = (**item).bounds.left;
        y = (**item).bounds.top + font.ascent;
        spacing = font.ascent + font.descent + font.leading;
        count = ScoreCount();
        if (!count) {
            GetIndString(text, applicationStrings, noScores);
            MoveTo((left + (**item).bounds.right - StringWidth(text)) / 2, y + 3 * spacing);
            DrawString(text);
        } else {
            for (i = 0; i < count; i++) {
                MoveTo(left, y);
                NumToString(i + 1, text);
                DrawString(text);
                DrawChar('.');
                MoveTo(left + 2 * font.widMax, y);
                GetScore(i, &score, text);
                DrawString(text);
                FormatAmount(score, text);
                MoveTo((**item).bounds.right - StringWidth(text), y);
                DrawString(text);
                /* Each 3000 points advances one title. The last title covers
                   all higher scores. String list entries start at one. */
                score /= pointsPerRank;
                if (score > lastRank)
                    score = lastRank;
                GetIndString(text, rankNames, score + 1);
                MoveTo((**item).bounds.right - 150, y);
                DrawString(text);
                y += spacing;
            }
        }
        UseItemStyle(0, &style);
        break;
    case closeItem:
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* The ten-second timer returns to the title. Item 4 draws the
   rankings, items 5 through 9 each display one picture frame. */
void InitLegends(ItemHandle item)
{
    short i;

    StartTimer(item, legendsDuration);
    SetItemHandler(item, 4, DrawLegends, 0);
    for (i = 0; i < 5; ++i) {
        SetItemHandler(item, 5 + i, DisplayPicture, 0);
        SetItemPicture(item, 5 + i, legendsSheet, colorLegendsSheet, i, displayDepth, false);
    }
    SetItemAlignment(item, 10, 1);
}

/* The title enables journal export only when the journal has text.
   Leave the title up for two minutes before showing scores. */
unsigned long TitleDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu, fileMenu;
    Handle text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            ParamText(titleParameter, 0, 0, 0);
        else {
            /* The title no longer needs the ending or river segments.
               Each function address tells the loader which one to release. */
            UnloadSeg((Ptr)EndingAction);
            UnloadSeg((Ptr)RiverDialog);
            ClearDialogKeys();
            StartTimer(item, titleDuration);
            swapColors = false;
            SetItemHandler(item, 1, TitlePicture, 0);
            TextFont(trailFont);
            TextSize(14);
            TextFace(bold);
            fileMenu = GetMHandle(fileMenuID);
            if (modelText) {
                text = (**modelText).hText;
                if (GetHandleSize(text))
                    EnableItem(fileMenu, exportLog);
                else
                    DisableItem(fileMenu, exportLog);
            }
            EnableItem(fileMenu, quitGame);
        }
        return DIALOG_RESOURCE(dialogStyle, titleSheet);
    case tickItem:
        QueueAction(LegendsDialog);
        break;
    case clickItem:
        gameMenu = GetMHandle(gameMenuID);
        fileMenu = GetMHandle(fileMenuID);
        switch (event->detail.where.h) {
        case loadButton:
            DisableItem(gameMenu, 1);
            DisableItem(fileMenu, exportLog);
            RestoreJourney();
            break;
        case travelButton:
            DisableItem(gameMenu, 1);
            DisableItem(fileMenu, exportLog);
            EnterLobby();
            break;
        default:
            QueueAction(LegendsDialog);
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* If the drawing surface was lost, close and reopen the item before
   repainting the visible area. A timer advances frames at most 30 times
   per second while the game's window is active. */
unsigned long TitlePicture(ItemHandle item, ItemEvent *event)
{
    short reset;
    long now;
    SpriteState *sprite;
    ItemEvent change;
    Rect bounds;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 0);
            titleImages = OpenImages(titleSheet, colorTitleSheet, 0, frameCount, displayDepth);
            titleFrames = (SpriteFrame *)NewPtr(frameCount * sizeof(SpriteFrame));
            LoadFrames(titleImages, titleFrames, 0, frameCount, true);
            bounds = (**item).bounds;
            InitAnimator(&titleAnimator, &bounds, 0, displayDepth, displayDevice);
            titleCount = 0;
            /* First and last frame, x and y, minimum and random pause,
               frame interval and number of cycles in each run. */
            AddTitleBounce(1, 9, 222, 113, 0, 0, 15, 1);
            AddTitleLoop(10, 12, 79, 152, 40, 30, 5, 3);
            AddTitleBounce(13, 15, 19, 128, 30, 40, 90, 1);
            AddTitleLoop(16, 17, 141, 158, 80, 80, 25, 1);
            AddTitleLoop(18, 19, 109, 158, 40, 80, 30, 1);
            /* The two sheets place these details differently. */
            if (displayDepth > 2) {
                AddTitleLoop(20, 29, 368, 161, 80, 300, 1, 1);
                AddTitleLoop(30, 37, 438, 166, 100, 300, 1, 1);
                AddTitleBounce(38, 40, 456, 194, 140, 300, 4, 1);
                AddTitleBounce(41, 42, 296, 186, 160, 300, 16, 1);
            } else {
                AddTitleLoop(20, 29, 368, 162, 40, 40, 3, 1);
                AddTitleLoop(30, 37, 438, 164, 60, 50, 2, 1);
                AddTitleLoop(38, 40, 456, 196, 50, 70, 20, 1);
                AddTitleLoop(41, 42, 296, 188, 40, 40, 15, 1);
            }
            AddTitleBounce(43, 44, 326, 275, 40, 100, 1, 3);
            AddTitleBounce(45, 46, 212, 205, 40, 60, 1, 3);

            sprite = CreateSprite(&titleAnimator, 0, 0, titleFrames, 0, frameCount, 0);
            SetFrameRange(sprite, 0, 0, 0, 0);
            ShiftSprite(sprite, 0, 9 - sprite->current.position.h, 9 - sprite->current.position.v);
            ShowSprite(sprite);
            nextTitleTick = TickCount();
        }
        break;
    case tickItem:
        CyclePictureColors();
        if (qd.thePort == FrontWindow() && !raftPaused) {
            now = TickCount();
            if (now >= nextTitleTick) {
                StepAnimator(&titleAnimator, 0, true, !(**item).suspendCount);
                nextTitleTick = TickCount() + 2;
            }
        }
        break;
    case drawItem:
        reset = event->detail.where.h;
        if (reset) {
            change.kind = closeItem;
            TitlePicture(item, &change);
            change.kind = openItem;
            TitlePicture(item, &change);
        }
        /* An update can expose only part of the picture. Paint that
           region without advancing the animation clock. */
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&titleAnimator, &bounds, false, true);
        break;
    case closeItem:
        CloseAnimator(&titleAnimator);
        DisposeImages(titleImages);
        DisposPtr((Ptr)titleFrames);
        StopTimer(item);
        break;
    case clickItem:
        break;
    default:
        return 0;
    }
    return 1;
}
