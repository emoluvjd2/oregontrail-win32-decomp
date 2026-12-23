/* Macintosh river crossings. The dialog checks the fare, the model
   rolls a result for this wagon, and the animation precedes the loss
   report. A wagon train waits for everyone's choice before animating. */
#include <Dialogs.h>
#include <Events.h>
#include <Memory.h>
#include <Menus.h>
#include <Resources.h>
#include <ToolUtils.h>
#include "items.h"
#include "images.h"
#include "wagon.h"

#pragma segment River

enum { fileMenu = 1001, saveGame = 2, exportLog = 4, exitGame = 6, quitGame };
enum { broadcast = 255 };
enum { kansasRiver, bigBlueRiver, greenRiver = 8, sodaSprings, snakeRiver = 11 };
enum { dead = 9, wagonReady = 8, partySize = 5 };
enum { enterCrossing = 10, readyToCross = 15, buyGoods = 20, applyLosses = 60 };
enum { drowningEvent = 53, trainDecision = 108, soloDecision, riverDecision = 130 };
enum { trailFont = 6322, wagonCountSize = 14 };
enum { riverChoices = 8070, tooShallow, ferryClosed, shortOfCash, shortOfClothes,
       riverInstructions };
enum { crossingTitle = 4, recoveredFirstLine, recoveredSecondLine, itemsLost, drownedSuffix };
enum { riverImagesID = 5310, colorRiverImagesID = 15310, frameCount = 18 };
enum { riverText = 3021, partyText = 1522, leaderDrowned = 25 };
enum { ferryCents = 500, guideClothes = 3, helpButton = 5 };

/* The model records depth in half feet. Floating takes at least
   1.5 feet of water and the ferry needs 2.5 feet. */
enum { minFloatHalfFeet = 3, minFerryHalfFeet = 5 };

Model *displayGame;
unsigned char localSlot;
short crossingActive;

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
void ReleaseFrames(SpriteFrame *frames, short count);
ItemHandle FindItem(ItemHandle item, short index);
void SetItemFace(ItemHandle item, short index, short value);
void SetItemSize(ItemHandle item, short index, short value);
void SetItemAlignment(ItemHandle item, short index, short value);
short GameRandom(short limit);
short CountFlags(const Model *model, short slot, unsigned char mask, unsigned char extraMask);
void BroadcastPartyEvent(unsigned char event, unsigned char slot, unsigned char member, Boolean flag);
long SendMessage(unsigned char kind, unsigned char recipient, short route, void *data,
                 short length, Boolean flag);
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra);
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SuspendIndexedItem(ItemHandle item, short index);
short UseItemStyle(ItemHandle item, ItemStyle *style);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);

enum { ford = 1, caulk, ferry, guide };
enum { safe, swamped, tipped, stuckInMud, wetSupplies };

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[partySize], unused;
} Crossing;

Crossing crossing;
short crossingChoice;
short crossingResult;
short crossingAnimation;

unsigned char crossingCount;
ItemStyle helpStyle;
ItemStyle lossStyle;

pascal void NumToString(long number, Str255 text);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
void AppendSupply(Str255 text, short item, long amount);
void StartCrossing(short choice);

unsigned long RiverDialog(ItemHandle, ItemEvent *);
unsigned long ShowRiver(ItemHandle, ItemEvent *);
unsigned long AnimateRiver(ItemHandle, ItemEvent *);
unsigned long WaitForCrossing(ItemHandle, ItemEvent *);
unsigned long CrossingNotice(ItemHandle, ItemEvent *);
unsigned long DrawCrossingLosses(ItemHandle, ItemEvent *);
unsigned long EndCrossing(ItemHandle, ItemEvent *);

unsigned char crossingHost;
short crossingRoute;
unsigned long crossingDeadline;
short readyCount;
short waitingCount;
short previousReady;
short previousWaiting;
Rect readyBounds;
Rect waitingBounds;

/* The diskette animation loads 18 frames, without the two snowy
   alternatives added on the CD. Only frames 7, 9 and 12 need masks. */
short displayDepth;
GDHandle displayDevice;
Boolean riverActive;
SpriteFrame *riverFrames;
SpriteFrame *riverMasks;
ImageListHandle riverImages;
Animator riverAnimator;
unsigned long riverTime;
short riverStep;

ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);
void MakeMask(SpriteFrame *, SpriteFrame *);

unsigned long NoCaulking(ItemHandle item, ItemEvent *event);
void DrawWagonCounts(short ready, short waiting, Rect readyArea, Rect waitingArea);
short RiverDifficulty(void);
unsigned long FerryCost(ItemHandle item, ItemEvent *event);
unsigned long NoFerry(ItemHandle item, ItemEvent *event);
void RiverNotice(ItemHandle item, ItemEvent *event);
unsigned long RiverHelp(ItemHandle item, ItemEvent *event);
unsigned long GuideCost(ItemHandle item, ItemEvent *event);
void LoseOxen(short chance);
void LosePeople(short chance);
void LoseSupplies(short chance);

/* The display calls openItem twice. First prepare the parameters,
   then disable the options unavailable here once the controls exist.
   DITL 8070 supplies the trailing zero in the width and both units. */
unsigned long RiverDialog(ItemHandle item, ItemEvent *event)
{
    Str255 width, depth;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            crossingActive = 1;
            crossingCount = displayGame->count;
            NumToString(displayGame->widthTensOfFeet, width);
            NumToString(displayGame->depthHalfFeet / 2, depth);
            depth[++depth[0]] = '.';
            if (displayGame->depthHalfFeet & 1)
                depth[++depth[0]] = '5';
            else
                depth[++depth[0]] = '0';
            ParamText(width, depth, 0, 0);
        } else {
            if (displayGame->landmark == bigBlueRiver || displayGame->landmark == snakeRiver)
                SuspendIndexedItem(item, ferry);
            if (displayGame->landmark != snakeRiver)
                SuspendIndexedItem(item, guide);
        }
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, riverChoices);
        else
            return DIALOG_RESOURCE(riverTrain, riverChoices);
    case clickItem:
        /* Floating needs at least 1.5 feet and the ferry needs 2.5.
           A ford is always available, regardless of depth. */
        if (event->detail.where.h == caulk && displayGame->depthHalfFeet < minFloatHalfFeet) {
            QueueAction(NoCaulking);
            return 1;
        }
        if (event->detail.where.h == ferry) {
            if (displayGame->depthHalfFeet < minFerryHalfFeet) {
                QueueAction(NoFerry);
                return 1;
            }
            if (displayGame->records[displayGame->slots[localSlot]].cents < ferryCents) {
                QueueAction(FerryCost);
                return 1;
            }
        }
        if (event->detail.where.h == guide &&
            displayGame->records[displayGame->slots[localSlot]].supplies[clothes] < guideClothes) {
            QueueAction(GuideCost);
            return 1;
        }
        if (event->detail.where.h == helpButton) {
            QueueAction(RiverHelp);
            return 1;
        }
        StartCrossing(event->detail.where.h);
        break;
    case closeItem:
        break;
    }
    return 1;
}

/* After the animation, EndCrossing rolls losses only for a tipped
   or swamped wagon. Depth is in half feet. A guide has already
   changed the choice to a ford or float. */
void RiverLosses(void)
{
    short depth;
    depth = displayGame->depthHalfFeet;
    switch (crossingChoice) {
    case ford:
        if (depth < 5) {
            LoseSupplies(GameRandom(30) + 10);
        } else {
            LoseSupplies(depth * 5);
            if (depth > 2)
                LoseOxen((depth - 2) * 5);
            if (depth > 5)
                LosePeople((depth - 5) * 5);
        }
        break;
    case caulk:
        LoseSupplies((RiverDifficulty() + 10) / 4);
        if (depth > 6)
            LosePeople((depth - 6) * 4 / 3);
        break;
    case ferry:
        LoseSupplies(80);
        LoseOxen(50);
        LosePeople(20);
        break;
    }
}

/* Both mud and wet supplies leave the animation on its safe path.
   The separate result selects the notice after the animation. */
void CrossRiver(void)
{
    short landmark, difficulty, depth;

    difficulty = RiverDifficulty();
    landmark = displayGame->landmark;
    depth = displayGame->depthHalfFeet;
    crossingAnimation = safe;
    crossingResult = safe;
    switch (crossingChoice) {
    case ford:
        /* Depth is in half feet. At two and a half feet the supplies
           get wet. At three feet or more a ford swamps the wagon. */
        if (depth < 5) {
            if ((landmark == greenRiver || landmark == snakeRiver) && GameRandom(100) < 16) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
            if (landmark == bigBlueRiver && GameRandom(100) < 40)
                crossingResult = stuckInMud;
        } else if (depth < 6) {
            crossingResult = wetSupplies;
        } else {
            crossingAnimation = swamped;
            crossingResult = swamped;
        }
        break;
    case caulk:
        /* Each difficulty point adds five percentage points to the
           risk of tipping while floating without a guide. */
        if (depth >= 5 && GameRandom(100) < difficulty * 5) {
            crossingAnimation = tipped;
            crossingResult = tipped;
        }
        break;
    case ferry:
        if (depth >= 5) {
            /* The ferry can tip on a sufficiently difficult crossing.
               Difficulty 6 through 10 gives a 5 percent risk. Above 10
               the risk doubles. */
            if ((difficulty > 10 && GameRandom(100) < 10)
                || (difficulty > 5 && difficulty <= 10 && GameRandom(100) < 5)) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
        }
        break;
    case guide:
        /* A guide chooses the method by depth and uses lower risks
           than the same crossing without help. */
        if (depth < 5) {
            crossingChoice = ford;
            if ((landmark == greenRiver || landmark == snakeRiver) && GameRandom(1000) < 32) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
            if (landmark == bigBlueRiver && GameRandom(100) < 8)
                crossingResult = stuckInMud;
        } else {
            crossingChoice = caulk;
            if (GameRandom(100) < difficulty) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
        }
        break;
    }
}

/* Explain why a caulked wagon cannot float in less than 1.5 feet of water. */
unsigned long NoCaulking(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, tooShallow);
        else
            return DIALOG_RESOURCE(riverTrain, tooShallow);
    }
    return 1;
}

/* Notify the host once the scene exists. AnimateRiver handles the
   sprites while CrossingNotice displays the title separately. */
unsigned long ShowRiver(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data) {
            SendModelCommand(enterCrossing, 0, 0, 0);
            SetDPItem(item, 1, AnimateRiver, 0);
        }
        return DIALOG_RESOURCE(crossingSceneStyle, riverImagesID);
    }
    return 0;
}

/* A crossing runs until the last scripted sprite leaves the list.
   A redraw may replay the elapsed steps without drawing them.
   EndCrossing handles the result after both scene panels close. */
unsigned long AnimateRiver(ItemHandle item, ItemEvent *event)
{
    short i, steps, offset, redraw;
    ItemEvent reset;
    Rect bounds;
    MenuHandle menu;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            /* The scripts are ordered by float, ferry and ford. Select
               scripts 7 through 9 for a safe crossing or 10 through
               12 for an accident. The other sprites share the scene. */
            if (crossingChoice == ford)
                offset = 2;
            else if (crossingChoice == caulk)
                offset = 0;
            else
                offset = 1;
            StartTimer(item, 0);
            riverFrames = (SpriteFrame *)NewPtr(frameCount * sizeof(SpriteFrame));
            riverMasks = (SpriteFrame *)NewPtr(frameCount * sizeof(SpriteFrame));
            riverImages = OpenImages(riverImagesID, colorRiverImagesID, 0, frameCount, displayDepth);
            LoadFrames(riverImages, riverFrames, 0, frameCount, true);
            bounds = (**item).bounds;
            InitAnimator(&riverAnimator, &bounds, 0, displayDepth, displayDevice);
            riverActive = true;
            MakeMask(&riverFrames[7], &riverMasks[7]);
            MakeMask(&riverFrames[9], &riverMasks[9]);
            MakeMask(&riverFrames[12], &riverMasks[12]);
            if (crossingAnimation == safe) {
                CreateSprite(&riverAnimator, riverImagesID, 7 + offset,
                             riverFrames, riverMasks, frameCount, -1);
                CreateSprite(&riverAnimator, riverImagesID, 1, riverFrames, 0, frameCount, 0);
            } else {
                for (i = 3; i <= 6; i++)
                    CreateSprite(&riverAnimator, riverImagesID, i, riverFrames, 0, frameCount, 0);
                CreateSprite(&riverAnimator, riverImagesID, 10 + offset,
                             riverFrames, riverMasks, frameCount, -1);
            }
            CreateSprite(&riverAnimator, riverImagesID, 2, riverFrames, 0, frameCount, 0);
            CreateSprite(&riverAnimator, riverImagesID, 0, riverFrames, 0, frameCount, 0);
            StepAnimator(&riverAnimator, 0, true, false);
            riverStep = 0;
        }
        break;
    case tickItem:
        if (riverActive) {
            if (riverAnimator.first) {
                if (!(**item).suspendCount && TickCount() >= riverTime) {
                    /* Three ticks between updates gives 20 frames per second. */
                    riverTime = TickCount() + 3;
                    StepAnimator(&riverAnimator, 0, true, true);
                    ++riverStep;
                }
            } else {
                CloseAction(ShowRiver);
                CloseAction(CrossingNotice);
                riverActive = false;
                QueueAction(EndCrossing);
            }
        }
        break;
    case drawItem:
        if (riverActive) {
            /* If the drawing surface was lost, rebuild the scene
               and advance the scripts to the previous frame. */
            redraw = event->detail.where.h;
            if (redraw) {
                reset.kind = closeItem;
                AnimateRiver(item, &reset);
                steps = riverStep;
                reset.kind = openItem;
                AnimateRiver(item, &reset);
                riverStep = steps;
                while (steps--)
                    StepAnimator(&riverAnimator, 0, true, false);
            }
            bounds = (**item).bounds;
            StepAnimator(&riverAnimator, &bounds, false, true);
        }
        break;
    case closeItem:
        CloseAnimator(&riverAnimator);
        DisposeImages(riverImages);
        ReleaseFrames(&riverMasks[7], 1);
        ReleaseFrames(&riverMasks[9], 1);
        ReleaseFrames(&riverMasks[12], 1);
        DisposPtr((Ptr)riverFrames);
        DisposPtr((Ptr)riverMasks);
        StopTimer(item);
        menu = GetMHandle(fileMenu);
        EnableItem(menu, exitGame);
        EnableItem(menu, quitGame);
        EnableItem(menu, saveGame);
        EnableItem(menu, exportLog);
        break;
    default:
        return 0;
    }
    return 1;
}

/* In a train, wait for the other wagons. If the host changes or
   the local flag is still clear after 300 ticks, close the wait
   panel and start the animation. */
unsigned long WaitForCrossing(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            crossingHost = displayGame->host;
            crossingRoute = displayGame->hostRoute;
            crossingDeadline = TickCount() + 300;
            field = FindItem(item, 2);
            readyBounds = (**field).bounds;
            StartTimer(item, 0);
            field = FindItem(item, 3);
            waitingBounds = (**field).bounds;
            SetItemSize(item, 1, wagonCountSize);
            SetItemFace(item, 1, bold);
            SetItemSize(item, 4, wagonCountSize);
            SetItemFace(item, 4, bold);
            SetItemSize(item, 5, wagonCountSize);
            SetItemFace(item, 5, bold);
            waitingCount = 0;
            readyCount = 0;
            previousWaiting = 0;
            previousReady = 0;
            /* Show the local wagon as ready until the host's first count
               arrives. Poll the model every quarter second. */
            DrawWagonCounts(1, displayGame->count - 1, readyBounds, waitingBounds);
            StartTimer(item, 15);
        }
        return DIALOG_RESOURCE(crossingWaitStyle, 6360);
    case tickItem:
        previousReady = readyCount;
        previousWaiting = waitingCount;
        readyCount = CountFlags(displayGame, -1, 0, wagonReady);
        waitingCount = displayGame->count - readyCount;
        /* The five-second deadline applies only when the host has yet
           to mark this wagon ready. Other wagons may take longer. */
        if (waitingCount == 0 ||
            (TickCount() > crossingDeadline &&
             !(displayGame->records[displayGame->slots[localSlot]].extraFlags & wagonReady)) ||
            displayGame->host != crossingHost || displayGame->hostRoute != crossingRoute) {
            DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
            CloseAction(WaitForCrossing);
            return 1;
        }
        if (readyCount == previousReady && waitingCount == previousWaiting)
            return 1;
        DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
        previousReady = readyCount;
        previousWaiting = waitingCount;
        break;
    case drawItem:
        DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
        break;
    case closeItem:
        StopTimer(item);
        QueueAction(ShowRiver);
        QueueAction(CrossingNotice);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Erase both counters so a shorter new count leaves no stale
   digits. QuickDraw places text by its baseline, one ascent below
   the top of each rectangle. */
void DrawWagonCounts(short ready, short waiting, Rect readyArea, Rect waitingArea)
{
    Str255 text;
    FontInfo info;
    short font, size, face;

    font = qd.thePort->txFont;
    size = qd.thePort->txSize;
    face = qd.thePort->txFace;
    TextFont(trailFont);
    TextSize(wagonCountSize);
    TextFace(bold);
    GetFontInfo(&info);
    NumToString(ready, text);
    EraseRect(&readyArea);
    MoveTo(readyArea.left, readyArea.top + info.ascent);
    DrawString(text);
    NumToString(waiting, text);
    EraseRect(&waitingArea);
    MoveTo(waitingArea.left, waitingArea.top + info.ascent);
    DrawString(text);
    TextFont(font);
    TextSize(size);
    TextFace(face);
}

/* Broadcast the choice, charge the local wagon and roll the crossing.
   The game asks SendMessage for 22 bytes starting at the eight-byte
   notice, the size of a Crossing. That read extends past the local
   record. The exact source expression for the size is unknown. */
void StartCrossing(short choice)
{
    short i;
    MenuHandle menu;
    struct {
        unsigned char command, slot;
        short supplies[supplyCount];
        long cents;
    } payment;
    struct {
        unsigned short year;
        unsigned char month, day, event, kind, detail;
    } notice;

    menu = GetMHandle(fileMenu);
    DisableItem(menu, quitGame);
    DisableItem(menu, exitGame);
    DisableItem(menu, saveGame);
    DisableItem(menu, exportLog);
    notice.year = displayGame->year;
    notice.month = displayGame->month;
    notice.day = displayGame->day;
    if (displayGame->count == 1)
        notice.event = soloDecision;
    else
        notice.event = trainDecision;
    /* Pack the wagon slot into the low five bits and the zero-based
       crossing method into the high three for JournalDecision. */
    notice.kind = riverDecision;
    notice.detail = localSlot + ((choice - 1) << 5);
    SendMessage(0, broadcast, 0, &notice, sizeof(Crossing), true);

    /* Send the host a change in inventory. A guide costs three
       sets of clothing and the ferry costs five dollars. */
    if (choice == guide || choice == ferry) {
        for (i = 0; i < supplyCount; ++i)
            payment.supplies[i] = 0;
        if (choice == guide) {
            payment.supplies[clothes] = -guideClothes;
            payment.cents = 0;
        } else
            payment.cents = -ferryCents;
        payment.slot = localSlot;
        payment.command = buyGoods;
        SendMessage(2, displayGame->host, displayGame->hostRoute, &payment, sizeof(payment), true);
    }
    crossingChoice = choice;
    CrossRiver();
    for (i = 0; i < supplyCount; ++i)
        crossing.lost[i] = 0;
    for (i = 0; i < partySize; ++i)
        crossing.drowned[i] = false;

    if (crossingCount == 1) {
        CloseAction(RiverDialog);
        QueueAction(ShowRiver);
        QueueAction(CrossingNotice);
    } else {
        SendModelCommand(readyToCross, 0, 0, 0);
        CloseAction(RiverDialog);
        QueueAction(WaitForCrossing);
    }
}

/* Supply the crossing title before the dialog opens, then set its
   alignment once the first text item exists. */
unsigned long CrossingNotice(ItemHandle item, ItemEvent *event)
{
    Str255 title;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(title, riverText, crossingTitle);
            ParamText(title, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(crossingCaptionStyle, 5400);
    }
    return 0;
}

/* Draw the local loss report while EndCrossing is open. */
unsigned long DrawCrossingLosses(ItemHandle item, ItemEvent *event)
{
    short i, count, x, y, lineHeight;
    FontInfo info;
    ItemStyle saved;
    Str255 text;

    switch (event->kind) {
    case drawItem:
        (**item).attributes = lossStyle;
        UseItemStyle(item, &saved);
        GetFontInfo(&info);
        x = (**item).bounds.left;
        y = (**item).bounds.top + info.ascent;
        lineHeight = info.ascent + info.descent + info.leading;
        /* Count affected supply types and people. A mishap can leave
           everyone and everything intact, which gets a two-line notice. */
        count = 0;
        for (i = 0; i < supplyCount; ++i)
            if (crossing.lost[i])
                ++count;
        for (i = 0; i < partySize; ++i)
            if (crossing.drowned[i])
                ++count;
        MoveTo(x, y);
        if (count == 0) {
            GetIndString(text, riverText, recoveredFirstLine);
            DrawString(text);
            y += lineHeight;
            MoveTo(x, y);
            GetIndString(text, riverText, recoveredSecondLine);
            DrawString(text);
        } else {
            GetIndString(text, riverText, itemsLost);
            DrawString(text);
            /* Start the list beside the heading on the same baseline.
               Reuse count for the quantity on each line. Oxen appear
               in yokes, with an unpaired ox rounded up. */
            x += 50;
            for (i = 0; i < supplyCount; ++i) {
                if (crossing.lost[i]) {
                    MoveTo(x, y);
                    text[0] = 0;
                    count = crossing.lost[i];
                    if (i == oxen)
                        count = (count + 1) / 2;
                    AppendSupply(text, i, count);
                    DrawString(text);
                    y += lineHeight;
                }
            }
            /* A leader's death replaces the individual notices. When
               the leader survives, member 1 uses the first stored name. */
            if (crossing.drowned[0]) {
                MoveTo(x, y);
                GetIndString(text, partyText, leaderDrowned);
                DrawString(text);
                y += lineHeight;
            } else {
                Record *party = &displayGame->records[displayGame->slots[localSlot]];
                for (i = 1; i < partySize; ++i) {
                    if (crossing.drowned[i]) {
                        MoveTo(x, y);
                        DrawString(party->names[i - 1]);
                        GetIndString(text, riverText, drownedSuffix);
                        DrawString(text);
                        y += lineHeight;
                    }
                }
            }
        }
        UseItemStyle(0, &saved);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Accumulated rain adds to each river's base risk.
   The diskette switch uses 9 (Soda Springs). Snake River is 11 and
   falls through without a case, just as on the CD. The original 68000
   code then uses the incoming D7. Leaving difficulty uninitialized
   reproduces this behavior with MPW C but is undefined in portable C. */
short RiverDifficulty(void)
{
    short difficulty;

    switch (displayGame->landmark) {
    case kansasRiver:  difficulty = 300; break;
    case bigBlueRiver: difficulty = 200; break;
    case greenRiver:   difficulty = 500; break;
    case sodaSprings:  difficulty = 700; break;
    }
    difficulty = (difficulty + displayGame->totalRain) / 100;
    return difficulty;
}

/* The command packet includes all five member flags. Report deaths
   separately only when at least one party member survives. */
void SendCrossingLosses(void)
{
    short i, drowned;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    crossing.command = applyLosses;
    crossing.slot = localSlot;
    SendMessage(2, displayGame->host, displayGame->hostRoute, &crossing, sizeof(crossing), true);
    for (i = 0, drowned = 0; i < partySize; ++i) {
        if (crossing.drowned[i] && party->healthCondition[i] != dead)
            ++drowned;
    }
    if (drowned && party->living - drowned > 0)
        BroadcastPartyEvent(drowningEvent, localSlot, drowned, false);
}

/* Explain why the wagon cannot pay the five-dollar ferry fare. */
unsigned long FerryCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, shortOfCash);
        else
            return DIALOG_RESOURCE(riverTrain, shortOfCash);
    }
    return 1;
}

/* Tell the party the ferry is closed when the depth falls below 2.5 feet. */
unsigned long NoFerry(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, ferryClosed);
        else
            return DIALOG_RESOURCE(riverTrain, ferryClosed);
    }
    return 1;
}

/* Clicking a notice returns to the crossing choices. */
void RiverNotice(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        break;
    case clickItem:
        QueueAction(RiverDialog);
        break;
    case closeItem:
        ClearDialogKeys();
        if (crossingCount != 1)
            StopTimer(item);
        break;
    }
}

/* Disable the same ferry and guide options in help as in the crossing menu. */
unsigned long RiverHelp(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if ((**item).data) {
            if (displayGame->landmark == bigBlueRiver || displayGame->landmark == snakeRiver)
                SuspendIndexedItem(item, ferry);
            if (displayGame->landmark != snakeRiver)
                SuspendIndexedItem(item, guide);
        }
        (**item).attributes = helpStyle;
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, riverInstructions);
        else
            return DIALOG_RESOURCE(riverTrain, riverInstructions);
    }
    return 1;
}

/* The guide asks for three sets of clothes. Warn when the wagon has fewer. */
unsigned long GuideCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, shortOfClothes);
        else
            return DIALOG_RESOURCE(riverTrain, shortOfClothes);
    }
    return 1;
}

/* Test once per pair, then cap the loss at the actual team size. */
void LoseOxen(short chance)
{
    short i, pairs;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    pairs = (party->supplies[oxen] + 1) / 2;
    for (i = 0; i < pairs; ++i)
        if (GameRandom(100) < chance)
            ++crossing.lost[oxen];
    crossing.lost[oxen] *= 2;
    if (crossing.lost[oxen] > party->supplies[oxen])
        crossing.lost[oxen] = party->supplies[oxen];
}

/* Only test the leader if the other rolls leave one survivor. */
void LosePeople(short chance)
{
    short member, remaining;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    remaining = party->living;
    for (member = 1; member < party->members; ++member) {
        if (party->healthCondition[member] != dead && GameRandom(100) < chance) {
            crossing.drowned[member] = 1;
            --remaining;
        }
    }
    if (remaining == 1 && party->healthCondition[0] != dead && GameRandom(100) < chance)
        crossing.drowned[0] = 1;
}

/* Roll once per supply type other than oxen, then choose how many
   units to lose. This edition has no wagon weight penalty. */
void LoseSupplies(short chance)
{
    short i;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    for (i = clothes; i <= food; ++i)
        if (party->supplies[i] && GameRandom(100) < chance)
            crossing.lost[i] = GameRandom(party->supplies[i] + 1);
}
