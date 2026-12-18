/* Macintosh diskette hunting game. This edition draws two species
   from a table of seven and uses one scale for the animal frames. */
#include <Dialogs.h>
#include <Events.h>
#include <Memory.h>
#include <Menus.h>
#include <Resources.h>
#include <ToolUtils.h>
#include "items.h"
#include "images.h"
#include "wagon.h"

#pragma segment Hunt

enum { fileMenu = 1001, saveGame = 2, exportLog = 4, exitGame = 6, quitGame };
enum { broadcast = 255 };
enum { trailFont = 6322, huntStyle = 0x030d, huntDialogID = 9160, huntIntroID };
enum { startHunt = 16, reportHunt = 6, huntedFood = 105 };
enum { changeButton = 1, finishButton, fieldItem };
enum { markerSound = 9002, hitSound, emptySound, introSound = 9007 };
enum { scenerySheet = 9160, firstAnimalSheet, colorScenerySheet = 19160, firstColorAnimalSheet };
enum { sceneryFrames = 20, maxAttempts = 20, maxActiveAnimals = 2, maxHits = 4 };
enum { fortKearney = 2, chimneyRock, fortLaramie, independenceRock, southPass,
       fortBridger, greenRiver, sodaSprings, fortHall, snakeRiver, fortBoise,
       blueMountains, fortWallaWalla };

Model *displayGame;
unsigned char localSlot;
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
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void StopEffect(void);
void QueueEffect(short id);
void PlayEffect(short id);
void EndDialogInteraction(void);
void OpenTrail(void);
void CloseAction(ItemAction action);
void MoveSprite(SpriteState *sprite);
void ReleaseFrames(SpriteFrame *frames, short count);
pascal void ClearBackground(Rect *area);
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra);
unsigned long HuntResults(ItemHandle item, ItemEvent *event);
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);
void MakeMask(SpriteFrame *, SpriteFrame *);

short displayDepth = 1;
GDHandle displayDevice;
Boolean reflectImage;
ItemStyle welcomeStyle = {trailFont, bold, srcOr, 14, 0};
Boolean colorDisplay, swapColors, hunting, repaintHunt;
unsigned char replaceOne, replaceTwo;
short foodShot, bulletsUsed, foodBroughtBack, huntCarryLimit;
unsigned short supplyLimits[] = {40, 50, 1980, 3, 3, 3, 2000};

/* The bottom of the sprite determines drawing order. Kind 2 uses
   a point five pixels above its bottom. Skip kind zero when comparing
   depths, but include it in the list position passed to InsertSprite. */
void OrderHuntSprite(Animator *animator, SpriteState *sprite)
{
    short index = 0;
    short bottom;
    SpriteState *other;

    bottom = sprite->current.destination.bottom;
    if (sprite->kind == 2)
        bottom -= 5;
    UnlinkSprite(animator, sprite);
    other = animator->first;
    while (other) {
        if (other->kind != 0 && bottom > other->current.destination.bottom) {
            InsertSprite(animator, sprite, index);
            return;
        }
        other = other->next;
        ++index;
    }
    AppendSprite(animator, sprite);
}

Boolean changeHuntScene;
short huntDuration;
unsigned short lastHuntMile;
Animator huntAnimator;
SpriteFrame *huntFrames;
short huntHits, animalCount, huntAttemptLimit;

void PrepareHuntEffects(void);
unsigned long HuntDialog(ItemHandle, ItemEvent *);
unsigned long HuntPanel(ItemHandle, ItemEvent *);
void AddHuntScenery(short first, short choices, short kind, short mode);
void UpdateHuntScenery(SpriteState *sprite);

/* Pause travel before opening the minigame. Set up the next panel on
   the first timer event, after the opening notice has been drawn. */
unsigned long HuntIntro(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SendModelCommand(startHunt, 0, 0, 0);
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 30);
            PrepareHuntEffects();
        }
        return DIALOG_RESOURCE(huntStyle, huntIntroID);
    case tickItem:
        StopTimer(item);
        QueueAction(HuntDialog);
        break;
    }
    return 1;
}

/* Mark this mile as hunted before clipping the haul to the wagon's
   remaining food capacity. The host also receives the number of rounds
   used, even if there is no room for the meat. */
void RecordHunt(unsigned char pounds, short used)
{
    Record *party;
    struct {
        unsigned short year;
        unsigned char month, day, event, slot, food;
    } message;
    MenuHandle menu;

    if (pounds)
        lastHuntMile = displayGame->totalMiles;
    party = &displayGame->records[displayGame->slots[localSlot]];
    if (party->supplies[food] + pounds > supplyLimits[food])
        pounds = supplyLimits[food] - party->supplies[food];
    SendModelCommand(reportHunt, pounds, used, 0);
    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = huntedFood;
    message.slot = localSlot;
    message.food = pounds;
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
    foodBroughtBack = pounds;
    bulletsUsed = used;
    swapColors = false;
    menu = GetMHandle(fileMenu);
    EnableItem(menu, exitGame);
    EnableItem(menu, quitGame);
    EnableItem(menu, saveGame);
    EnableItem(menu, exportLog);
    QueueAction(HuntResults);
}

/* Move the three shot effects high in the heap and lock them while
   the hunt is open. CloseHunt unlocks the same sound resources. */
void PrepareHuntEffects(void)
{
    short id;
    Handle effect;

    for (id = markerSound; id <= emptySound; id++) {
        effect = GetResource('snd ', id);
        if (effect) {
            MoveHHi(effect);
            HLock(effect);
        }
    }
    PlayEffect(introSound);
}

/* End the dialog and let the Memory Manager move the shot sounds again. */
void CloseHunt(void)
{
    short id;
    Handle effect;

    EndDialogInteraction();
    for (id = markerSound; id <= emptySound; id++) {
        effect = GetResource('snd ', id);
        if (effect)
            HUnlock(effect);
    }
}

/* The buttons pass requests to HuntPanel. Its next timer update
   changes the scenery or tallies the result of the hunt. */
unsigned long HuntDialog(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetItemHandler(item, fieldItem, HuntPanel, 0);
        return DIALOG_RESOURCE(huntStyle, huntDialogID);
    case clickItem:
        switch (event->detail.where.h) {
        case changeButton:
            changeHuntScene = true;
            break;
        case finishButton:
            huntDuration = 0;
            break;
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

enum { buffalo, deer, rabbit, squirrel, elk, bear, pronghorn, animalTypes };

/* All six tables use the same species order. The haul in pounds
   starts at minimumWeight and gains a random amount below weightVariation.
   animalFrameCount is the last frame index on each sheet. The last
   animalEndFrames images play after a hit. */
short weightVariation[animalTypes] = {270, 25, 2, 1, 180, 30, 10};
short minimumWeight[animalTypes] = {250, 35, 1, 1, 175, 90, 20};
short animalDelay[animalTypes] = {3, 2, 2, 2, 2, 2, 2};
short animalStep[animalTypes] = {3, 8, 9, 7, 6, 4, 10};
short animalEndFrames[animalTypes] = {2, 2, 1, 1, 2, 2, 2};
short animalFrameCount[animalTypes] = {5, 4, 3, 3, 4, 5, 4};
RGBColor huntGray = { 0xb0a4, 0xb0a4, 0xb0a4 };
RGBColor huntBlue = { 0x2600, 0xc900, 0xff00 };
RGBColor huntWhite = { 0xffff, 0xffff, 0xffff };
RGBColor huntGreen = { 0, 0xc900, 0x1b00 };
RGBColor huntYellow = { 0xff00, 0xf66d, 0x8997 };
short huntSeconds[] = {20, 30, 45, 60, 90, 120};
short animalChance[animalTypes];
short huntSnow, huntChanceTotal, huntRegion;
RGBColor huntSky, huntGround;
Boolean huntWinter, huntGrass, huntWater, huntWest;

/* Add the species to the weighted draw for this part of the trail.
   MPW C keeps the additions at the sites in the seasonal tests. */
#define ADD_SPECIES(index, chance) \
    do { animalChance[index] = chance; huntChanceTotal += chance; ++kinds; } while (0)
#define DROP_SPECIES(index) \
    do { huntChanceTotal -= animalChance[index]; animalChance[index] = 0; --kinds; } while (0)

/* Use the season and landmark to choose scenery and eligible species.
   Eliminate species at random until two remain. Their weights then
   determine which one AddAnimal puts on the field each time. */
void BeginHunt(void)
{
    MenuHandle menu;
    short landmark, month, weather;
    short firstMonth, lastMonth;
    short i, kinds;
    unsigned char skyIndex, groundIndex;

    menu = GetMHandle(fileMenu);
    DisableItem(menu, quitGame);
    DisableItem(menu, exitGame);
    DisableItem(menu, saveGame);
    DisableItem(menu, exportLog);
    landmark = displayGame->landmark;
    month = displayGame->month;
    weather = displayGame->weather;
    huntSnow = displayGame->totalSnow;
    /* Match the painted bands to the indexed colors on the image
       sheets. The color unpacker substitutes these palette indices. */
    huntSky = huntBlue;
    skyIndex = 182;
    /* Only the eight-bit palette has separate seasonal colors. */
    if (displayDepth < 8 || displayDepth > 8) {
        huntGround = huntGreen;
        groundIndex = 166;
    } else {
        if (weather > 1) {
            huntSky = huntGray;
            skyIndex = 196;
        }
        huntGround = huntYellow;
        groundIndex = 86;

        /* Choose the months with green ground for this stretch of trail.
           At Fort Laramie the inverted interval excludes every month. */
        if (landmark == fortLaramie) {
            firstMonth = 99;
            lastMonth = -1;
        } else if (landmark < independenceRock) {
            firstMonth = 4;
            lastMonth = 9;
        } else if (landmark < blueMountains) {
            firstMonth = 4;
            lastMonth = 5;
        } else if (landmark == blueMountains) {
            firstMonth = 4;
            lastMonth = 10;
        } else {
            firstMonth = 3;
            lastMonth = 10;
        }
        if (month >= firstMonth && month <= lastMonth) {
            huntGround = huntGreen;
            groundIndex = 166;
        }
        if (huntSnow) {
            huntGround = huntWhite;
            groundIndex = 0;
        }
    }
    huntWinter = false;
    huntGrass = true;
    huntWater = false;
    if (landmark == fortLaramie)
        huntGrass = false;
    if (landmark > fortLaramie) {
        huntWest = true;
        if (landmark == independenceRock || (landmark > southPass && landmark < snakeRiver) || landmark > blueMountains)
            huntWater = true;
    } else {
        huntWest = false;
        if (landmark < fortKearney)
            huntWater = true;
        if (month < 4 || month > 9)
            huntWinter = true;
    }

    /* Compare mileage with the last hunt that produced meat. A different
       mile doubles the small-game weights before one of them is removed. */
    for (i = 0; i < animalTypes; ++i)
        animalChance[i] = 0;
    huntChanceTotal = 40;
    animalChance[rabbit] = 20;
    animalChance[squirrel] = 20;
    if (lastHuntMile != (unsigned short)displayGame->totalMiles) {
        huntChanceTotal *= 2;
        animalChance[rabbit] *= 2;
        animalChance[squirrel] *= 2;
    }
    kinds = 2;
    if (landmark < fortHall || landmark > fortWallaWalla)
        ADD_SPECIES(deer, 25);
    else
        ADD_SPECIES(deer, 10);
    if (landmark < fortBridger)
        ADD_SPECIES(buffalo, 15);
    else
        ADD_SPECIES(buffalo, 8);
    if (landmark > fortKearney && landmark < blueMountains) {
        if (landmark == chimneyRock || landmark == fortBoise)
            ADD_SPECIES(pronghorn, 7);
        else
            ADD_SPECIES(pronghorn, 20);
    }
    if (landmark == fortLaramie || (landmark > fortHall && landmark < fortWallaWalla))
        ADD_SPECIES(elk, 8);
    else if (landmark > fortLaramie)
        ADD_SPECIES(elk, 15);
    if (month < 11 && month > 3) {
        if (landmark > fortBoise)
            ADD_SPECIES(bear, 10);
        else if (landmark > independenceRock)
            ADD_SPECIES(bear, 5);
    }

    /* At a new location discard either rabbit or squirrel first.
       Randomly remove whole species until just two remain. */
    if (lastHuntMile != (unsigned short)displayGame->totalMiles) {
        i = GameRandom(2) + rabbit;
        huntChanceTotal -= animalChance[i];
        animalChance[i] = 0;
        --kinds;
    }
    while (kinds > 2) {
        i = GameRandom(animalTypes);
        if (animalChance[i])
            DROP_SPECIES(i);
    }
    huntRegion = 1;
    if (landmark < independenceRock)
        huntRegion = 0;
    swapColors = true;
    replaceTwo = groundIndex;
    replaceOne = skyIndex;
    huntCarryLimit = 100;
    /* The carrying limit indexes the records directly here. The
       results routine instead uses the active slot map. */
    if (displayGame->records[localSlot].living > 1)
        huntCarryLimit *= 2;
    if (hunting) {
        ++activityDepth;
        QueueAction(HuntIntro);
    } else {
        EnableItem(menu, exitGame);
        EnableItem(menu, quitGame);
        EnableItem(menu, saveGame);
        EnableItem(menu, exportLog);
    }
}

#undef ADD_SPECIES
#undef DROP_SPECIES

/* The region and foreground are sprites. Color screens paint the
   sky above the horizon and fill the open field behind them. */
void DrawHuntScene(Rect *area)
{
    Rect fill;

    if (displayDepth != 1) {
        if (repaintHunt) {
            RGBForeColor(&huntSky);
            fill = *area;
            fill.bottom = 34;
            PaintRect(&fill);
        }
        RGBForeColor(&huntGround);
        fill = *area;
        fill.top = 59;
        fill.bottom = 234;
        PaintRect(&fill);
    } else
        ClearBackground(area);
    ForeColor(blackColor);
}

/* Changing scenes resets the hit and animal counts. The total pounds,
   shots already fired and deadline carry over. The ammunition limit
   still applies to the entire hunt. */
void ResetHunt(void)
{
    short variety, count, base;

    if (colorDisplay)
        variety = 2;
    else
        variety = 4;
    changeHuntScene = false;
    huntHits = 0;
    animalCount = 0;
    huntAttemptLimit = displayGame->records[displayGame->slots[localSlot]].supplies[ammunition];
    if (huntAttemptLimit > maxAttempts)
        huntAttemptLimit = maxAttempts;
    /* Each group of scenery has a snowy counterpart eight frames
       later. The eastern grass also uses it during winter. */
    if (!huntWater) {
        base = 1;
        if (!huntGrass)
            base += 3;
        count = GameRandom(variety - 1) + base;
        base = 0;
        if (huntSnow)
            base = 8;
        while (count--)
            AddHuntScenery(base + 4, 2, 2, -1);
    }
    base = 1;
    if (huntWater)
        base += 2;
    count = GameRandom(variety - 1) + base;
    base = 0;
    if (huntSnow || (!huntWest && huntWinter))
        base = 8;
    while (count--) {
        if (huntGrass) {
            if (huntWest)
                AddHuntScenery(base + 9, 3, 2, -1);
            else
                AddHuntScenery(base + 7, 1, 2, -1);
        }
    }
    animalCount = 0;
}

SpriteFrame *sceneryMasks;
void AddHuntScenery(short first, short choices, short kind, short mode)
{
    SpriteState *sprite;
    short frame, x, y;

    frame = first + GameRandom(choices);
    sprite = CreateSprite(&huntAnimator, 0, 0, huntFrames, sceneryMasks, sceneryFrames, mode);
    SetFrameRange(sprite, frame, frame, frame, UpdateHuntScenery);
    sprite->kind = kind;
    /* The 494 by 166 pixel field starts at (9, 59). Reserve room
       for the entire sprite when choosing its upper left corner. */
    x = GameRandom(494 - (sprite->current.destination.right - sprite->current.destination.left)) + 9;
    y = GameRandom(166 - (sprite->current.destination.bottom - sprite->current.destination.top)) + 59;
    ShiftSprite(sprite, 0, x - sprite->current.position.h, y - sprite->current.position.v);
    OrderHuntSprite(&huntAnimator, sprite);
}

void UpdateHuntScenery(SpriteState *sprite)
{
    if (!sprite->current.visible)
        ShowSprite(sprite);
    if (changeHuntScene) {
        HideSprite(sprite);
        sprite->remove = 1;
    }
}

typedef struct {
    SpriteFrame *right, *left;
} AnimalFrames;
AnimalFrames animalImages[animalTypes], animalMasks[animalTypes];

enum { firstAnimalKind = -8, firstFinalKind = 3 };
void MoveAnimal(SpriteState *sprite);

void AddAnimal(void)
{
    SpriteState *sprite;
    short pick, species, chance, fromLeft, y;
    short first, last, x;

    if (animalCount >= maxActiveAnimals || huntHits >= maxHits)
        return;
    ++animalCount;
    pick = animalTypes;
    species = -1;
    /* Draw a number below the sum of all weights. Walking the table
       backwards gives each species a range as wide as its weight. */
    chance = GameRandom(huntChanceTotal);
    while (species == -1) {
        --pick;
        if (pick < 0) {
            --animalCount;
            return;
        }
        if (chance < animalChance[pick])
            species = pick;
        else
            chance -= animalChance[pick];
    }

    first = 0;
    last = animalFrameCount[species] - animalEndFrames[species];
    fromLeft = GameRandom(2);
    if (fromLeft) {
        sprite = CreateSprite(&huntAnimator, 0, 0, animalImages[species].right,
                              animalMasks[species].right, animalFrameCount[species] + 1, -1);
        x = 9 - (sprite->current.destination.right - sprite->current.destination.left);
        sprite->dx = animalStep[species];
    } else {
        sprite = CreateSprite(&huntAnimator, 0, 0, animalImages[species].left,
                              animalMasks[species].left, animalFrameCount[species] + 1, -1);
        x = 503;
        sprite->dx = -animalStep[species];
    }

    sprite->kind = species + firstAnimalKind;
    SetFrameRange(sprite, first, first, last, MoveAnimal);
    sprite->moveDelay = 1;
    sprite->frameDelay = animalDelay[species];
    y = GameRandom(166 - (sprite->current.destination.bottom - sprite->current.destination.top)) + 59;
    ShiftSprite(sprite, 0, x - sprite->current.position.h, y - sprite->current.position.v);
    OrderHuntSprite(&huntAnimator, sprite);
    ShowSprite(sprite);
}

Boolean markerActive;
short markerTicks, huntAttempts, huntPounds;

void MoveHuntMarker(SpriteState *marker);

/* Animate a click from the center of the lower border to the point
   selected in the panel. The marker occupies the first drawing slot. */
void StartHuntMarker(Point where)
{
    SpriteState *marker;
    short width, height;

    if (markerActive != false)
        return;
    if (huntAttempts < huntAttemptLimit) {
        StopEffect();
        QueueEffect(markerSound);
        ++huntAttempts;
        marker = CreateSprite(&huntAnimator, 0, 0, huntFrames, 0, sceneryFrames, 1);
        marker->kind = 0;
        UnlinkSprite(&huntAnimator, marker);
        InsertSprite(&huntAnimator, marker, 1);
        SetFrameRange(marker, 3, 3, 3, MoveHuntMarker);
        width = 256 - where.h;
        height = 228 - where.v;
        if (width < 0)
            width = -width;
        if (height < 0)
            height = -height;
        /* Use the longer axis to set the flight time, one animation
           step per 20 pixels. A nearer click needs no intermediate step. */
        markerTicks = (width > height ? width : height) / 20;
        ShiftSprite(marker, 0, 256 - marker->current.position.h, 228 - marker->current.position.v);
        ShiftSprite(marker, markerTicks, where.h - marker->current.position.h,
                    where.v - marker->current.position.v);
        ShowSprite(marker);
        markerActive = true;
    } else {
        StopEffect();
        QueueEffect(emptySound);
    }
}

/* Once the marker arrives, visit sprites in drawing order. Kind 2
   blocks a point without changing the total. Animals change to their
   final animation by moving up 11 in the sprite kind table. */
void MoveHuntMarker(SpriteState *marker)
{
    SpriteState *sprite;
    short species, reduction;

    if (markerActive) {
        if (changeHuntScene) {
            HideSprite(marker);
            marker->remove = 1;
            markerActive = false;
            return;
        }
        if (markerTicks) {
            MoveSprite(marker);
            --markerTicks;
            return;
        }
        HideSprite(marker);
        marker->remove = 1;
        markerActive = false;
        sprite = huntAnimator.first;
        species = -1;
        while (sprite) {
            if (sprite != marker) {
                if ((sprite->kind < 0 || sprite->kind == 2) &&
                        PtInRect(marker->current.position, &sprite->current.destination)) {
                    if (sprite->kind < 0) {
                        species = sprite->kind - firstAnimalKind;
                        /* Rabbit and squirrel keep their chance of reappearing.
                           For other species reduce both the weight in the draw and
                           the total used for the next random choice. */
                        if (species != rabbit && species != squirrel) {
                            reduction = animalChance[species] / 2;
                            animalChance[species] -= reduction;
                            if (lastHuntMile != (unsigned short)displayGame->totalMiles && animalChance[species] == 1) {
                                ++reduction;
                                --animalChance[species];
                            }
                            huntChanceTotal -= reduction;
                        }
                        huntPounds += minimumWeight[species] + GameRandom(weightVariation[species]);
                        sprite->kind += 11;
                        ++huntHits;
                        StopEffect();
                        QueueEffect(hitSound);
                    }
                    return;
                }
            }
            sprite = sprite->next;
        }
    }
}

/* Active animals use negative kinds. After an intersection they
   switch to their final frames and stop moving across the field. */
void MoveAnimal(SpriteState *sprite)
{
    short species, first, last;

    if (sprite->remove || changeHuntScene) {
        sprite->remove = 1;
        HideSprite(sprite);
        --animalCount;
        return;
    }
    if (sprite->kind >= firstFinalKind) {
        if (sprite->dx != 0) {
            species = sprite->kind - firstFinalKind;
            last = animalFrameCount[species];
            first = last - animalEndFrames[species] + 1;
            SetFrameRange(sprite, first, first, last, MoveAnimal);
            sprite->dx = 0;
            sprite->dy = 0;
            sprite->moveDelay = 0;
            --animalCount;
        } else if (sprite->currentFrame == sprite->lastFrame)
            sprite->frameDelay = 0;
        return;
    }
    if (sprite->dx < 0) {
        if (sprite->current.position.h <=
            9 - (sprite->current.destination.right - sprite->current.destination.left)) {
            sprite->remove = 1;
            --animalCount;
        }
    } else if (sprite->current.position.h >= 503) {
        sprite->remove = 1;
        --animalCount;
    }

    /* Only turn while the sprite fits entirely inside the play area. */
    if (GameRandom(100) < 2 && sprite->current.destination.left >= 9 &&
        sprite->current.destination.right <= 503) {
        sprite->dx = -sprite->dx;
        species = sprite->kind - firstAnimalKind;
        first = 0;
        last = animalFrameCount[species] - animalEndFrames[species];
        if (sprite->dx > 0) {
            sprite->current.image = *animalImages[species].right;
            sprite->current.mask = *animalMasks[species].right;
            sprite->images = animalImages[species].right;
            sprite->masks = animalMasks[species].right;
        } else {
            sprite->current.image = *animalImages[species].left;
            sprite->current.mask = *animalMasks[species].left;
            sprite->images = animalImages[species].left;
            sprite->masks = animalMasks[species].left;
        }
        SetFrameRange(sprite, first, first, last, MoveAnimal);
    }
}

typedef struct {
    ImageListHandle right, left;
} AnimalSheets;
AnimalSheets animalSheets[animalTypes];
Boolean huntLoaded[animalTypes + 1];
Boolean huntMasked[animalTypes + 1][sceneryFrames];
ImageListHandle huntScenery;
unsigned long huntEnd, huntNext;
CursHandle huntCursor;

/* The panel owns the image sheets, masks and timer for one hunt.
   Shots and scene changes take effect through sprite callbacks.
   Keep the timer running until the last shot lands or Finish is used. */
unsigned long HuntPanel(ItemHandle item, ItemEvent *event)
{
    short i, j;
    ItemEvent reset;
    short attempts, pounds, redraw, remaining, drawRate;
    SpriteState *sprite;
    Point mouse;
    Rect bounds;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            break;
        StartTimer(item, 0);
        /* Row zero is scenery. Row i+1 keeps track of each species
           whose frames must be released when the dialog closes. */
        for (i = 0; i <= animalTypes; ++i) {
            huntLoaded[i] = false;
            for (j = 0; j < sceneryFrames; ++j)
                huntMasked[i][j] = false;
        }
        huntLoaded[0] = true;
        huntScenery = OpenImages(scenerySheet, colorScenerySheet, 0, sceneryFrames, displayDepth);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                huntLoaded[i + 1] = true;
                reflectImage = false;
                animalSheets[i].right = OpenImages(i + firstAnimalSheet, i + firstColorAnimalSheet, 0,
                                                  animalFrameCount[i] + 1, displayDepth);
                reflectImage = true;
                animalSheets[i].left = OpenImages(i + firstAnimalSheet, i + firstColorAnimalSheet, 0,
                                                 animalFrameCount[i] + 1, displayDepth);
                reflectImage = false;
            }
        }
        huntFrames = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * sceneryFrames);
        sceneryMasks = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * sceneryFrames);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                animalImages[i].right = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1));
                animalMasks[i].right = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1));
                animalImages[i].left = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1));
                animalMasks[i].left = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1));
            }
        }
        LoadFrames(huntScenery, huntFrames, 0, sceneryFrames, true);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                reflectImage = false;
                LoadFrames(animalSheets[i].right, animalImages[i].right, 0, animalFrameCount[i] + 1, true);
                reflectImage = true;
                LoadFrames(animalSheets[i].left, animalImages[i].left, 0, animalFrameCount[i] + 1, true);
                reflectImage = false;
            }
        }
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                for (j = 0; j < animalFrameCount[i] + 1; ++j) {
                    MakeMask(&animalImages[i].right[j], &animalMasks[i].right[j]);
                    MakeMask(&animalImages[i].left[j], &animalMasks[i].left[j]);
                    huntMasked[i + 1][j] = true;
                }
            }
        }
        /* Only visible scenery needs a mask. The snowy versions are
           eight frames farther along this sheet. */
        j = 0;
        if (huntSnow)
            j = 8;
        if (huntGrass) {
            if (!huntWest) {
                if (!huntSnow && huntWinter)
                    j = 8;
                MakeMask(&huntFrames[j + 7], &sceneryMasks[j + 7]);
                huntMasked[0][j + 7] = true;
            } else {
                MakeMask(&huntFrames[j + 9], &sceneryMasks[j + 9]);
                MakeMask(&huntFrames[j + 10], &sceneryMasks[j + 10]);
                MakeMask(&huntFrames[j + 11], &sceneryMasks[j + 11]);
                huntMasked[0][j + 9] = true;
                huntMasked[0][j + 10] = true;
                huntMasked[0][j + 11] = true;
            }
        }
        j = 0;
        if (huntSnow)
            j = 8;
        if (!huntWater) {
            for (i = j + 4; i <= j + 5; ++i) {
                MakeMask(&huntFrames[i], &sceneryMasks[i]);
                huntMasked[0][i] = true;
            }
        }
        bounds = (**item).bounds;
        InitAnimator(&huntAnimator, &bounds, 0, displayDepth, displayDevice);
        if (colorDisplay)
            huntAnimator.background = DrawHuntScene;
        /* The setting numbers start at one. TickCount measures time
           in sixtieths of a second. */
        huntDuration = huntSeconds[displayGame->huntTimeIndex - 1] * 60;
        huntEnd = TickCount() + huntDuration;

        /* The first two frames are alternate horizons, the third
           sits at the bottom of the play area. */
        sprite = CreateSprite(&huntAnimator, 0, 0, huntFrames, 0, sceneryFrames, 0);
        SetFrameRange(sprite, huntRegion, huntRegion, huntRegion, 0);
        ShiftSprite(sprite, 0, 9 - sprite->current.position.h, 34 - sprite->current.position.v);
        ShowSprite(sprite);
        sprite = CreateSprite(&huntAnimator, 0, 0, huntFrames, 0, sceneryFrames, 0);
        SetFrameRange(sprite, 2, 2, 2, 0);
        ShiftSprite(sprite, 0, 9 - sprite->current.position.h, 225 - sprite->current.position.v);
        ShowSprite(sprite);
        markerActive = false;
        huntPounds = 0;
        huntAttempts = 0;
        huntCursor = GetCursor(128);
        ResetHunt();
        break;

    case clickItem:
        StartHuntMarker(event->detail.where);
        break;

    case tickItem:
        GetMouse(&mouse);
        if (FrontWindow() == qd.thePort) {
            if (PtInRect(mouse, &(**item).bounds))
                SetCursor(*huntCursor);
            else
                SetCursor(&qd.arrow);
        }
        if (TickCount() < huntNext)
            break;
        /* The fixed deadline determines when the timer expires.
           The Finish button ends play early by zeroing huntDuration. */
        if (huntDuration) {
            huntNext = TickCount() + 3;
            if (huntNext - 3 > huntEnd && !markerActive)
                huntDuration = 0;
            drawRate = 50;
            /* A roll of 7 can add an animal. At the last successful
               hunting mile the range triples from 50 to 150. */
            if (lastHuntMile == (unsigned short)displayGame->totalMiles)
                drawRate *= 3;
            /* Recover the current tick from the next update, then
               leave three seconds before the end for a new sprite. */
            if (GameRandom(drawRate) == 7 && huntNext - 3 + 180 < huntEnd)
                AddAnimal();
            StepAnimator(&huntAnimator, 0, true, !(**item).suspendCount);
            if (changeHuntScene) {
                ResetHunt();
                StepAnimator(&huntAnimator, 0, true, !(**item).suspendCount);
            }
        } else {
            OpenTrail();
            /* Keep the total for the result screen, but credit the wagon
               only with what the party can carry. */
            foodShot = huntPounds;
            if (huntPounds > huntCarryLimit)
                huntPounds = huntCarryLimit;
            RecordHunt(huntPounds, huntAttempts);
            CloseAction(HuntDialog);
            --activityDepth;
        }
        break;

    case drawItem:
        /* Rebuild the display after a reset and restore the counters.
           The initialization path computes a fresh deadline. */
        repaintHunt = true;
        redraw = event->detail.where.h;
        if (redraw) {
            reset.kind = closeItem;
            HuntPanel(item, &reset);
            attempts = huntAttempts;
            pounds = huntPounds;
            remaining = huntDuration;
            reset.kind = openItem;
            HuntPanel(item, &reset);
            huntAttempts = attempts;
            huntPounds = pounds;
            huntDuration = remaining;
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&huntAnimator, &bounds, false, true);
        break;

    case closeItem:
        StopTimer(item);
        SetCursor(&qd.arrow);
        CloseAnimator(&huntAnimator);
        if (huntLoaded[0])
            DisposeImages(huntScenery);
        for (i = 0; i < animalTypes; ++i) {
            if (huntLoaded[i + 1]) {
                DisposeImages(animalSheets[i].right);
                DisposeImages(animalSheets[i].left);
            }
        }
        for (j = 0; j < sceneryFrames; ++j)
            if (huntMasked[0][j])
                ReleaseFrames(&sceneryMasks[j], 1);
        for (i = 0; i < animalTypes; ++i) {
            for (j = 0; j < sceneryFrames; ++j) {
                if (huntMasked[i + 1][j]) {
                    ReleaseFrames(&animalMasks[i].right[j], 1);
                    ReleaseFrames(&animalMasks[i].left[j], 1);
                }
            }
        }
        if (huntLoaded[0]) {
            DisposPtr((Ptr)huntFrames);
            DisposPtr((Ptr)sceneryMasks);
        }
        for (i = 0; i < animalTypes; ++i) {
            if (huntLoaded[i + 1]) {
                DisposPtr((Ptr)animalImages[i].right);
                DisposPtr((Ptr)animalMasks[i].right);
                DisposPtr((Ptr)animalImages[i].left);
                DisposPtr((Ptr)animalMasks[i].left);
            }
        }
        break;
    default:
        return 0;
    }
    return 1;
}
