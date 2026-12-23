/* Raft down the Columbia River. The local wagon steers around rocks
   while a marker on the map tracks progress toward the landing. */
#include <Dialogs.h>
#include <Events.h>
#include <Memory.h>
#include <Menus.h>
#include <Resources.h>
#include <ToolUtils.h>
#include "items.h"
#include "images.h"
#include "wagon.h"

#pragma segment Raft

enum { fileMenu = 1001, saveGame = 2, exportLog = 4, exitGame = 6, quitGame };
enum { partySize = 5, dead = 9, startRaft = 11 };
enum { playfield = 9200, raftIntroduction = 9201 };
enum { raftSheet = 9200, bankSheet, colorRaftSheet = 19200, colorBankSheet };
enum { riverText = 3021, trailFont = 6322, drowningSound = 9001, impactSound = 9006 };
enum { recoveredFirstLine = 5, recoveredSecondLine, itemsLost, drownedSuffix };
enum { leftBankKind = -1, rightBankKind = -2, raftKind = -3, markerKind = -4, firstRockKind = -5 };
enum { frameCount = 11, maxRocks = 3, noPreviousLane = -999 };
enum { tripLength = 1340, rockInterval = 20, clearRun = 150, reportTime = 100 };

Model *displayGame;
unsigned char localSlot;
Model *game;
short activityDepth;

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
void HideSprite(SpriteState *sprite);
void UnlinkSprite(Animator *animator, SpriteState *sprite);
SpriteState *InsertSprite(Animator *animator, SpriteState *sprite, short index);
SpriteState *AppendSprite(Animator *animator, SpriteState *sprite);
short GameRandom(short limit);
long SendMessage(unsigned char kind, unsigned char recipient, short route, void *data,
                 short length, Boolean flag);
void QueueAction(ItemAction action);
void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void StopEffect(void);
void PlayEffect(short id);
void AppendSupply(Str255 text, short item, long amount);
pascal void AppendString(Str255 suffix, Str255 text);
void FinishRafting(void);
unsigned long RaftAction(ItemHandle item, ItemEvent *event);
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);
void MakeMask(SpriteFrame *, SpriteFrame *);

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[partySize], unused;
} Crossing;

short displayDepth;
GDHandle displayDevice;
Boolean reflectImage;
ItemStyle welcomeStyle;
ItemStyle lossStyle;

Record raftParty;
Crossing raftDamage;
Boolean raftDrowned[partySize];
Animator raftAnimator;
SpriteFrame *raftFrames;
SpriteFrame *raftMasks;
SpriteFrame *leftBank;
SpriteFrame *rightBank;
short raftWidth;
short raftLeft;
short raftDirection;
Boolean paintSky;
RGBColor raftSky;
RGBColor raftWater;
RGBColor raftBorder;

unsigned long RaftIntro(ItemHandle item, ItemEvent *event);
void UpdateRaftMarker(SpriteState *sprite);

unsigned long RaftDialog(ItemHandle item, ItemEvent *event);

short rockCount;
short rockY[maxRocks];
short raftPause;
float rockDrift[maxRocks];
float rockSlope[maxRocks];
Boolean rockActive[maxRocks];

RGBColor raftPanel;
unsigned char leaderSpace[4];
unsigned char memberSpace[4];

ImageListHandle raftImages;
ImageListHandle rightImages;
ImageListHandle leftImages;
short raftTicks;
short rockCooldown;
short rockLimit;
short probeX;
Boolean detailedRaft;
Boolean raftPaused;
unsigned long raftNextTick;

void CreateRock(void);

short rockX[maxRocks];

void CreateRaftMarker(void);
void CreateRaft(void);
void SteerRaft(SpriteState *sprite);
void CreateBanks(Animator *animator);
void SetRaftFrameDelay(SpriteState *sprite);
void MoveRock(SpriteState *sprite);
void PlaceBeforeKind(Animator *animator, SpriteState *sprite, short kind);
void DrawRaftBackground(Rect *clip);
void LoseRaftOxen(short chance);
void LoseRaftMembers(short chance);
void LoseRaftSupplies(short chance);
void ReportRaftDamage(void);

/* Tell the host this wagon has started rafting. Keep a local copy
   of the party and track everyone lost over the whole trip. */
void BeginRafting(void)
{
    MenuHandle menu;
    short i;

    menu = GetMHandle(fileMenu);
    DisableItem(menu, exitGame);
    DisableItem(menu, quitGame);
    DisableItem(menu, saveGame);
    DisableItem(menu, exportLog);
    raftDamage.slot = localSlot;
    raftDamage.command = startRaft;
    SendMessage(2, displayGame->host, displayGame->hostRoute, &raftDamage, sizeof(raftDamage), true);
    raftParty = displayGame->records[displayGame->slots[localSlot]];
    for (i = 0; i < partySize; ++i)
        raftDrowned[i] = false;
    QueueAction(RaftIntro);
}

/* The intro loads the resource for a collision before the
   timed handoff to the play area. */
unsigned long RaftIntro(ItemHandle item, ItemEvent *event)
{
    Handle effect;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 30);
            effect = GetResource('snd ', impactSound);
            if (effect) {
                MoveHHi(effect);
                HLock(effect);
            }
        }
        return DIALOG_RESOURCE(foregroundStyle, raftIntroduction);
    case tickItem:
        StopTimer(item);
        QueueAction(RaftDialog);
        break;
    }
    return 1;
}

/* DITL 9200 hosts the playfield in item one. Closing the parent
   clears the QuickDraw clipping region. */
unsigned long RaftDialog(ItemHandle item, ItemEvent *event)
{
    RgnHandle clip;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDPItem(item, 1, RaftAction, 0);
        return DIALOG_RESOURCE(foregroundStyle, playfield);
    case closeItem:
        clip = NewRgn();
        SetClip(clip);
        DisposeRgn(clip);
        /* Fall through. */
    default:
        return 0;
        /* MPW retains the unreachable return below only when the
           last case has a break. Both releases contain that return. */
        break;
    }
    return 1;
}

/* Keep the timer running during a collision but suspend movement
   until the report is dismissed. Redraw at both ends of the pause. */
unsigned long RaftAction(ItemHandle item, ItemEvent *event)
{
    short i, remaining, redraw;
    SpriteState *sprite;
    ItemEvent reset;
    Rect bounds;
    Point mouse;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            break;
        StartTimer(item, 0);
        raftImages = OpenImages(raftSheet, colorRaftSheet, 0, frameCount, displayDepth);
        rightImages = OpenImages(bankSheet, colorBankSheet, 0, frameCount, displayDepth);
        /* The two banks share an image sheet. Reflect the left bank
           both when opening the images and when loading its frames. */
        reflectImage = true;
        leftImages = OpenImages(bankSheet, colorBankSheet, 0, frameCount, displayDepth);
        reflectImage = false;
        raftFrames = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * frameCount);
        leftBank = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * frameCount);
        rightBank = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * frameCount);
        raftMasks = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * frameCount);
        LoadFrames(raftImages, raftFrames, 0, frameCount, true);
        LoadFrames(rightImages, rightBank, 0, frameCount, true);
        reflectImage = true;
        LoadFrames(leftImages, leftBank, 0, frameCount, true);
        reflectImage = false;
        /* Frames 2 to 4 hold the raft, 5 to 10 the rocks. */
        for (i = 2; i <= 4; ++i)
            MakeMask(&raftFrames[i], &raftMasks[i]);
        for (i = 5; i <= 10; ++i)
            MakeMask(&raftFrames[i], &raftMasks[i]);

        bounds = (**item).bounds;
        InitAnimator(&raftAnimator, &bounds, 0, displayDepth, displayDevice);
        raftTicks = tripLength;
        CreateRaft();
        CreateRaftMarker();
        CreateBanks(&raftAnimator);
        rockCount = 0;
        rockCooldown = rockInterval;
        for (i = 0; i < maxRocks; ++i)
            rockActive[i] = false;
        CreateRock();
        sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, 0, frameCount, 0);
        SetFrameRange(sprite, 0, 0, 0, 0);
        ShiftSprite(sprite, 0, 416 - sprite->current.position.h, 8 - sprite->current.position.v);
        ShowSprite(sprite);

        /* Higher rainfall lowers the limit on simultaneous rocks.
           The animation only has three rock slots. */
        rockLimit = 4 - (game->totalRain - 400) / 150;
        if (rockLimit < 1)
            rockLimit = 1;
        if (rockLimit > maxRocks)
            rockLimit = maxRocks;
        detailedRaft = false;
        if (displayDepth > 2)
            detailedRaft = true;
        /* The first rock is already on screen. Forget its lane here
           so the following rock also starts with a fresh reference. */
        probeX = noPreviousLane;
        break;
    case tickItem:
        /* The countdown forces a redraw at both ends of the report.
           A click skips ahead to the final redraw. */
        if (raftPause == 1 || raftPause == reportTime) {
            raftPause--;
            reset.kind = drawItem;
            RaftAction(item, &reset);
        }
        if (TickCount() >= raftNextTick) {
            if (raftPause) {
                raftPause--;
                raftNextTick = TickCount() + 2;
            } else {
                raftDirection = 0;
                if (FrontWindow() == qd.thePort && !raftPaused) {
                    GetMouse(&mouse);
                    if (mouse.h > raftLeft + raftWidth)
                        raftDirection = 1;
                    else if (mouse.h < raftLeft)
                        raftDirection = -1;
                }
                if (rockCooldown)
                    --rockCooldown;
                /* raftTicks measures progress downriver. At depths above two
                   bits, each update consumes two units instead of one. */
                if (raftTicks-- && raftParty.living != 0) {
                    if (displayDepth > 2)
                        --raftTicks;
                    raftNextTick = TickCount() + 3;
                    /* One chance in forty, or always if the water is empty.
                       Leave the last stretch clear for the landing. */
                    if ((GameRandom(40) == 7 || !rockCount) && !rockCooldown &&
                        raftTicks > clearRun && rockCount < rockLimit) {
                        rockCooldown = rockInterval;
                        CreateRock();
                    }
                    StepAnimator(&raftAnimator, 0, true, !(**item).suspendCount);
                } else {
                    FinishRafting();
                    --activityDepth;
                }
            }
        }
        break;
    case drawItem:
        (**item).attributes = lossStyle;
        /* When rebuilding the display, keep the remaining steps to
           the landing even though initialization resets the counter. */
        redraw = event->detail.where.h;
        if (redraw) {
            reset.kind = closeItem;
            RaftAction(item, &reset);
            remaining = raftTicks;
            reset.kind = openItem;
            RaftAction(item, &reset);
            raftTicks = remaining;
        }
        if (raftPause) {
            paintSky = true;
            ReportRaftDamage();
        } else {
            bounds = (**qd.thePort->visRgn).rgnBBox;
            paintSky = true;
            StepAnimator(&raftAnimator, &bounds, false, true);
        }
        break;
    case closeItem:
        /* The original teardown releases the three frame lists.
           It has no corresponding disposal here for raftMasks. */
        CloseAnimator(&raftAnimator);
        DisposeImages(raftImages);
        DisposPtr((Ptr)raftFrames);
        DisposeImages(rightImages);
        DisposPtr((Ptr)rightBank);
        DisposeImages(leftImages);
        DisposPtr((Ptr)leftBank);
        StopTimer(item);
        break;
    case clickItem:
        if (raftPause)
            raftPause = 1;
        break;
    default:
        return 0;
    }
    return 1;
}

/* The right-hand marker travels up the side of the play area. */
void CreateRaftMarker(void)
{
    SpriteState *sprite;
    short last, first;

    first = 1;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, 0, frameCount, 0);
    sprite->kind = markerKind;
    SetFrameRange(sprite, first, first, last, UpdateRaftMarker);
    sprite->dx = 0;
    sprite->dy = -1;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    ShiftSprite(sprite, 0, 462 - sprite->current.position.h, 290 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* For every five units of progress the marker moves one pixel up.
   The seven slopes trace the bends in the map. The two straight
   stretches still use the same calculation with a zero slope. */
void UpdateRaftMarker(SpriteState *sprite)
{
    short progress;
    float x;

    progress = (tripLength - raftTicks) / 5;
    if (progress < 19) {
        x = 0.166666667 * progress + 464;
    } else if (progress < 46) {
        x = 0.0 * (progress - 19) + 466;
    } else if (progress < 115) {
        x = 0.144927537 * (progress - 46) + 466;
    } else if (progress < 154) {
        x = -0.333333334 * (progress - 115) + 475;
    } else if (progress < 192) {
        x = -0.105263158 * (progress - 154) + 462;
    } else if (progress < 221) {
        x = -0.379310345 * (progress - 192) + 457;
    } else {
        x = 0.0 * (progress - 221) + 446;
    }
    sprite->dx = x - sprite->current.position.h;
    sprite->dy = 290 - progress - sprite->current.position.v;
}

/* Start in the straight-ahead frame, centered on x = 190.
   Steering and collision checks use the left edge of the raft. */
void CreateRaft(void)
{
    SpriteState *sprite;
    short last, first;

    first = 3;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, raftMasks, frameCount, -1);
    sprite->kind = raftKind;
    SetFrameRange(sprite, first, first, last, SteerRaft);
    sprite->dx = 0;
    sprite->dy = 0;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    raftWidth = sprite->current.destination.right - sprite->current.destination.left;
    raftLeft = 190 - raftWidth / 2;
    ShiftSprite(sprite, 0, raftLeft - sprite->current.position.h, 210 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Select frames 2, 3 and 4 for the three steering directions.
   At either bank the game cancels the step and recenters the frame. */
void SteerRaft(SpriteState *sprite)
{
    sprite->dx = raftDirection * 4;
    sprite->dy = 0;
    raftLeft += sprite->dx;
    if (raftLeft > 350) {
        raftLeft = 350;
        sprite->dx = 0;
        raftDirection = 0;
    }
    if (raftLeft < 10) {
        raftLeft = 10;
        sprite->dx = 0;
        raftDirection = 0;
    }
    if (raftDirection + 3 != sprite->currentFrame)
        SetFrameRange(sprite, raftDirection + 3, raftDirection + 3, raftDirection + 3, SteerRaft);
}

/* Both banks cycle through eleven frames. Their first delays
   differ, then SetRaftFrameDelay sets a five-tick interval. */
void CreateBanks(Animator *animator)
{
    SpriteState *sprite;
    short last, first;

    animator->background = DrawRaftBackground;
    first = 0;
    last = first + 10;
    sprite = CreateSprite(&raftAnimator, 0, 0, leftBank, 0, frameCount, 0);
    sprite->kind = leftBankKind;
    SetFrameRange(sprite, first, first, last, SetRaftFrameDelay);
    sprite->dx = 0;
    sprite->dy = 0;
    sprite->moveDelay = 0;
    sprite->frameDelay = 1;
    ShiftSprite(sprite, 0, 7 - sprite->current.position.h, 9 - sprite->current.position.v);
    ShowSprite(sprite);

    first = 0;
    last = first + 10;
    sprite = CreateSprite(&raftAnimator, 0, 0, rightBank, 0, frameCount, 0);
    sprite->kind = rightBankKind;
    SetFrameRange(sprite, first, first, last, SetRaftFrameDelay);
    sprite->dx = 0;
    sprite->dy = 0;
    sprite->moveDelay = 0;
    sprite->frameDelay = 5;
    ShiftSprite(sprite, 0, 327 - sprite->current.position.h, 9 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Both riverbanks switch to a five-step frame delay after their
   staggered starts. */
void SetRaftFrameDelay(SpriteState *sprite)
{
    sprite->frameDelay = 5;
}

/* Start in one of eight lanes, leaving a gap of at least 15
   units from the previous choice. The slope gives each rock
   a slight outward drift as its image grows downstream. */
void CreateRock(void)
{
    SpriteState *sprite;
    short first, last, slot, lane, distance;

    slot = 0;
    while (rockActive[slot])
        ++slot;
    rockActive[slot] = true;
    ++rockCount;
    first = 10;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, raftMasks, frameCount, -1);
    sprite->kind = firstRockKind - slot;
    distance = 0;
    /* With no previous lane, the first roll supplies the reference
       and the next rolls must move at least three lanes away. Adjacent
       lanes differ by seven and a separation of 14 still fails. */
    while (distance > -15 && distance < 15) {
        lane = 23 - 7 * GameRandom(8);
        if (probeX == noPreviousLane)
            probeX = lane;
        distance = lane - probeX;
    }
    probeX = lane;
    /* Lane offsets are measured in pairs of pixels from x = 189.
       The slope sets horizontal drift per pixel of descent. */
    rockSlope[slot] = 0.0178 * lane;
    rockX[slot] = 189 + 2 * lane;
    rockY[slot] = 39;
    rockDrift[slot] = 0;
    SetFrameRange(sprite, first, first, last, MoveRock);
    sprite->dx = 0;
    sprite->dy = 0;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    PlaceBeforeKind(&raftAnimator, sprite, raftKind);
    ShiftSprite(sprite, 0, rockX[slot] - sprite->current.position.h, 39 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Each band follows the raft's outline for the left, straight
   and right frames. Test both the top and the base of the rock. */
#define TEST_RAFT_BAND(topY, bottomY, l1, r1, l2, r2, l3, r3) \
    band.top = topY; \
    band.bottom = bottomY; \
    if (raftDirection == -1) { \
        band.left = raftLeft + l1; \
        band.right = raftLeft + r1; \
    } else if (raftDirection == 0) { \
        band.left = raftLeft + l2; \
        band.right = raftLeft + r2; \
    } else { \
        band.left = raftLeft + l3; \
        band.right = raftLeft + r3; \
    } \
    if (SectRect(&band, &top, &overlap)) \
        return true; \
    if (SectRect(&band, &base, &overlap)) \
        return true;

/* Approximate a rock with a narrow top and a wider base. First
   reject rocks outside the raft's 60-pixel span or its vertical
   range. A collision then needs overlap with one of four bands
   for the current steering direction. */
Boolean RockHitsRaft(SpriteState *sprite)
{
    Rect band, top, base, overlap;

    top.top = sprite->current.position.v + 5;
    top.bottom = sprite->current.position.v + 21;
    top.left = sprite->current.position.h + 21;
    top.right = sprite->current.position.h + 49;
    base.top = sprite->current.position.v + 21;
    base.bottom = sprite->current.position.v + 31;
    base.left = sprite->current.position.h + 1;
    base.right = sprite->current.position.h + 64;
    if (base.bottom < 210)
        return false;
    if (top.top > 254)
        return false;
    if (base.right < raftLeft)
        return false;
    if (base.left > raftLeft + 60)
        return false;
    TEST_RAFT_BAND(210, 217, 21, 41, 16, 36, 26, 46)
    TEST_RAFT_BAND(218, 222, 12, 40, 17, 45, 23, 49)
    TEST_RAFT_BAND(222, 240,  8, 48, 11, 50, 13, 53)
    TEST_RAFT_BAND(240, 253,  6, 58,  5, 57,  5, 57)
    return false;
}

#undef TEST_RAFT_BAND

/* Sprite kinds -5 through -7 select the three rock slots.
   A collision removes the sprite and starts the loss report.
   Otherwise the rock gets larger as it moves downstream. */
void MoveRock(SpriteState *sprite)
{
    short i, slot, frame;
    Boolean hit;

    slot = firstRockKind - sprite->kind;
    hit = RockHitsRaft(sprite);
    if (hit) {
        StopEffect();
        PlayEffect(impactSound);
        for (i = 0; i < partySize; ++i)
            raftDamage.drowned[i] = false;
        for (i = 0; i < supplyCount; ++i)
            raftDamage.lost[i] = 0;
        raftPause = reportTime;
        /* Roll separately for each supply, yoke and traveler.
           Each number is the chance in 100 of a loss roll succeeding. */
        LoseRaftSupplies(50);
        LoseRaftOxen(40);
        LoseRaftMembers(40);
        /* Cap each reported loss at the amount actually aboard the raft. */
        for (i = 0; i < supplyCount; ++i) {
            if (raftParty.supplies[i] > raftDamage.lost[i])
                raftParty.supplies[i] -= raftDamage.lost[i];
            else {
                raftDamage.lost[i] = raftParty.supplies[i];
                raftParty.supplies[i] = 0;
            }
        }
        sprite->remove = true;
        rockActive[slot] = false;
        --rockCount;
    } else {
        rockY[slot] = sprite->current.position.v;
        /* Accumulate sideways drift over each two-pixel descent.
           Carry the remainder into the next step. */
        rockDrift[slot] += rockSlope[slot] * 2;
        sprite->frameDelay = 0;
        sprite->dx = 0;
        sprite->dy = 2;
        if (rockSlope[slot] < 0) {
            if (rockDrift[slot] < -2) {
                sprite->dx = -2;
                rockDrift[slot] += 2;
            }
        } else if (rockSlope[slot] > 0) {
            if (rockDrift[slot] > 2) {
                sprite->dx = 2;
                rockDrift[slot] -= 2;
            }
        }
        if (rockY[slot] > 313) {
            HideSprite(sprite);
            sprite->remove = true;
            rockActive[slot] = false;
            --rockCount;
        } else {
            if (rockY[slot] < 64)
                frame = 10;
            else {
                frame = 10 - (rockY[slot] - 39) / 12;
                if (frame < 5)
                    frame = 5;
            }
            if (frame != sprite->currentFrame)
                SetFrameRange(sprite, frame, frame, frame, MoveRock);
        }
    }
}

/* Insert each rock immediately before the raft in the sprite list.
   If there is no raft, put the rock at the end. */
void PlaceBeforeKind(Animator *animator, SpriteState *sprite, short kind)
{
    short index = 0;
    SpriteState *other;

    UnlinkSprite(animator, sprite);
    other = animator->first;
    while (other) {
        if (other->kind == kind) {
            InsertSprite(animator, sprite, index);
            return;
        }
        other = other->next;
        ++index;
    }
    AppendSprite(animator, sprite);
}

/* The first pass draws the sky and the vertical divider. During
   animation only the water needs repainting behind the sprites. */
void DrawRaftBackground(Rect *clip)
{
    /* QuickDraw applies the clip. Suppress MPW's unused parameter warning. */
#pragma unused(clip)
    Rect area;

    if (paintSky) {
        if (displayDepth == 1)
            PenPat(&qd.white);
        else
            RGBForeColor(&raftSky);
        SetRect(&area, 88, 9, 327, 36);
        PaintRect(&area);
        if (displayDepth == 1)
            PenPat(&qd.gray);
        else
            RGBForeColor(&raftWater);
        SetRect(&area, 9, 36, 414, 313);
        PaintRect(&area);
        if (displayDepth != 1)
            RGBForeColor(&raftBorder);
        PenPat(&qd.white);
        MoveTo(415, 9);
        LineTo(415, 313);
        ForeColor(blackColor);
        PenNormal();
        MoveTo(414, 9);
        LineTo(414, 313);
        paintSky = false;
    } else {
        if (displayDepth == 1)
            PenPat(&qd.gray);
        else
            RGBForeColor(&raftWater);
        SetRect(&area, 9, 36, 414, 313);
        PaintRect(&area);
        ForeColor(blackColor);
        PenNormal();
    }
}

/* Each pair of oxen gets one roll. Clamp the last loss when
   an odd number of animals remains. */
void LoseRaftOxen(short chance)
{
    short i, pairs;

    pairs = (raftParty.supplies[oxen] + 1) / 2;
    for (i = 0; i < pairs; ++i)
        if (GameRandom(100) < chance)
            ++raftDamage.lost[oxen];
    raftDamage.lost[oxen] *= 2;
    if (raftDamage.lost[oxen] > raftParty.supplies[oxen])
        raftDamage.lost[oxen] = raftParty.supplies[oxen];
}

/* The leader can drown only when no companions survive.
   Keep separate flags for this accident and for the full trip. */
void LoseRaftMembers(short chance)
{
    short i;

    for (i = 1; i < raftParty.members; ++i) {
        if (raftParty.healthCondition[i] != dead && GameRandom(100) < chance) {
            raftDamage.drowned[i] = true;
            raftParty.healthCondition[i] = dead;
            raftDrowned[i] = true;
            --raftParty.living;
        }
    }
    if (raftParty.living == 1 && raftParty.healthCondition[0] != dead &&
        GameRandom(100) < chance) {
        raftDamage.drowned[0] = true;
        raftParty.healthCondition[0] = dead;
        raftDrowned[0] = true;
        --raftParty.living;
    }
}

/* Oxen are handled by the pair in LoseRaftOxen. For each other
   supply a successful roll can lose anything from zero to the
   entire amount still aboard. */
void LoseRaftSupplies(short chance)
{
    short i;

    for (i = 1; i <= food; ++i)
        if (raftParty.supplies[i] && GameRandom(100) < chance)
            raftDamage.lost[i] = GameRandom(raftParty.supplies[i] + 1);
}

/* Continue in a second column just below the heading. */
#define NEXT_LOSS_LINE() \
    y += lineHeight; \
    if (y > area.bottom) { \
        x += 200; \
        y = area.top + 10 + lineHeight + lineHeight; \
    }

/* The heading depends on whether anyone or anything was lost.
   Display the supplies first, counting oxen in yokes, then the
   names of the drowned. The leader's name is stored separately. */
void ReportRaftDamage(void)
{
    Rect area;
    short x;
    FontInfo info;
    Str255 text, suffix;
    short font, face, mode, size;
    short i, y, lineHeight, losses;
    Boolean drowned;

    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(trailFont);
    TextFace(bold);
    TextSize(12);
    if (displayDepth == 1)
        PenPat(&qd.white);
    else
        RGBForeColor(&raftPanel);
    SetRect(&area, 9, 150, 414, 300);
    PaintRect(&area);
    ForeColor(blackColor);
    PenNormal();
    FrameRect(&area);
    InsetRect(&area, 3, 3);
    PenSize(2, 2);
    FrameRect(&area);
    InsetRect(&area, 3, 3);
    PenSize(1, 1);
    GetFontInfo(&info);
    lineHeight = info.ascent + info.descent + info.leading;
    x = area.left + 10;
    y = area.top + 10 + lineHeight;

    /* Count affected supply types and travelers to choose the
       heading. Individual quantities are read again for each line. */
    losses = 0;
    for (i = 0; i < supplyCount; ++i)
        if (raftDamage.lost[i])
            ++losses;
    for (i = 0; i < partySize; ++i)
        if (raftDamage.drowned[i])
            ++losses;
    MoveTo(x, y);
    if (!losses) {
        GetIndString(text, riverText, recoveredFirstLine);
        DrawString(text);
        y += lineHeight;
        MoveTo(x, y);
        GetIndString(text, riverText, recoveredSecondLine);
        DrawString(text);
    } else {
        GetIndString(text, riverText, itemsLost);
        DrawString(text);
        x += 20;
        y += lineHeight;
        /* Each lost supply takes one line. An unpaired ox still counts
           as a yoke in the report. */
        for (i = 0; i < supplyCount; ++i) {
            if (raftDamage.lost[i]) {
                MoveTo(x, y);
                text[0] = 0;
                losses = raftDamage.lost[i];
                if (i == oxen)
                    losses = (losses + 1) / 2;
                AppendSupply(text, i, losses);
                DrawString(text);
                NEXT_LOSS_LINE()
            }
        }
        drowned = false;
        if (raftDamage.drowned[0]) {
            drowned = true;
            MoveTo(x, y);
            text[0] = 0;
            GetIndString(suffix, riverText, drownedSuffix);
            AppendString(displayGame->leaderNames[displayGame->slots[localSlot]], text);
            AppendString(leaderSpace, text);
            AppendString(suffix, text);
            DrawString(text);
            NEXT_LOSS_LINE()
        }
        /* Member zero was the leader. Companion names start at index zero
           for the first remaining member. */
        for (i = 1; i < partySize; ++i) {
            if (raftDamage.drowned[i]) {
                drowned = true;
                MoveTo(x, y);
                text[0] = 0;
                GetIndString(suffix, riverText, drownedSuffix);
                AppendString(raftParty.names[i - 1], text);
                AppendString(memberSpace, text);
                AppendString(suffix, text);
                DrawString(text);
                NEXT_LOSS_LINE()
            }
        }
        if (drowned)
            PlayEffect(drowningSound);
    }
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
}

#undef NEXT_LOSS_LINE
