/* Trail simulation and network updates. The host advances game on a
   vertical retrace timer. Every player, including the host, draws from
   displayGame after receiving a complete update. */
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <TextEdit.h>
#include <Files.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>
#include <Retrace.h>
#include "items.h"
#include "wagon.h"

enum {
    occupationBanker, occupationBlacksmith, occupationCarpenter, occupationDoctor,
    occupationFarmer, occupationMerchant, occupationSaddlemaker, occupationTeacher
};

enum {
    needOx = 1, needWheel = 2, needAxle = 4, needTongue = 8,
    wagonHunting = 16, wagonShopping = 32, wagonBlocked = 64, wagonPaused = 128
};

Boolean HasOccupation(const Model *model, short occupation);

void CopyModel(Model *model, Model *copy);

short GameRandom(short limit);

short CountFlags(const Model *model, short slot,
                 unsigned char mask, unsigned char extraMask);

enum { armFracture, legFracture, snakeBiteCondition, dead = 9, healthyMember = 255 };

void RollSupplyLoss(short chance, Record *party, short *lost);

short ChoosePartyMember(const Record *party);

Model *game;

Model *displayGame;

signed char temperatures[6][12] = {
    { 19,  23,  33,  46,  55,  65,  70,  68,  60,  49,  35,  24},
    { 13,  18,  26,  39,  49,  59,  65,  63,  53,  41,  27,  17},
    { 13,  17,  22,  32,  42,  52,  61,  59,  48,  37,  23,  16},
    { 10,  14,  22,  33,  42,  51,  59,  57,  47,  36,  21,  11},
    { 20,  26,  32,  40,  48,  55,  64,  62,  53,  42,  30,  22},
    { 28,  33,  36,  41,  47,  51,  56,  56,  53,  44,  36,  31}
};

short precipitation[6][12] = {
    { 39,  42,  78,  99, 144, 144, 117, 120, 126,  90,  57,  45},
    { 15,  15,  30,  63,  90,  99,  81,  66,  48,  30,  15,  15},
    { 15,  15,  27,  48,  63,  39,  30,  18,  27,  27,  21,  15},
    { 15,  21,  36,  69,  75,  39,  24,  15,  33,  42,  24,  18},
    { 45,  39,  39,  36,  36,  27,   9,   9,  18,  30,  39,  42},
    {171, 123, 108,  69,  63,  48,  15,  30,  51,  99, 162, 192}
};

signed char monthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

enum { kansasRiver = 0, bigBlueRiver = 1, greenRiver = 8, snakeRiver = 11 };

void NextDay(void);

Boolean RollPrecipitation(void);

short RollTemperature(void);

void ChooseParty(Record **party, short *slot);

void DelayTravel(short days);

void SetRiverDimensions(void);

enum { maxPayload = 570, broadcast = 255, eventCount = 8, modelInterval = 75 };
enum { journalPacket, modelPacket, commandPacket, eventPacket = 7 };
enum {
    trainActive = 1, trainMoving = 2, trainResting = 4, trainDelayed = 8,
    trainCrossing = 16, trainFinished = 32
};

unsigned char sender;
short senderRoute;

long SendMessage(unsigned char kind, unsigned char recipient, short route,
                 void *data, short length, Boolean flag);

typedef struct {
    unsigned short year;
    unsigned char month, day, event, detail;
} DatedEvent;

void BroadcastTrailEvent(unsigned char event);

void BroadcastEventDetail(unsigned char event, unsigned char detail);

void BroadcastPartyEvent(unsigned char event, unsigned char slot,
                         unsigned char member, Boolean flag);

typedef struct {
    unsigned char kind, detail;
    short first, second;
} PartyEvent;

void SendPartyEvent(unsigned char recipient, short route, unsigned char kind,
                    unsigned char detail, short first, short second);

enum {
    heavyFog, hailStorm, lostTrail, wrongTrail, roughTrail, impassableTrail,
    snowboundTrain, blizzard, severeStorm, noGrass, noWater, badWater,
    snowboundWagon,
    findFood = 20, oxWanders, oxSaved, sickOx, deadOx, wildFruit,
    brokenArm, brokenLeg, lostMember, snakeBite, noOxen = 35
};

void SnowboundWagon(void);

void LoseTrail(void);

void FindFood(Record *party, short slot);

void OxWanders(void);

void LoseMember(void);

void SnakeBite(void);

void BrokenLimb(void);

void RoughTrail(void);

void CheckWaterAndGrass(void);

void SickOx(void);

enum {
    stormWeather = 7, blizzardWeather, hailWeather,
    pendingWeather = 128
};

void FogOrHail(void);

void SevereWeather(void);

short MinimumOxen(void);

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[5], unused;
} Crossing;

unsigned char localSlot;

unsigned short supplyLimits[];

enum {
    partFixed = 30, carpenterHelp, blacksmithHelp, partReplaced, wagonDisabled,
    foundWagon = 63, theft, wagonFire
};

/* Commands shared by the trail controls, store and minigames. */
enum {
    setRations, seekTrade, setPace, restTrain, stopTrain, resumeTrain,
    reportHunt, enterStore, leaveStore, enterCrossing = 10, startRaft,
    requestPause, pauseWagon, unpauseWagon, readyToCross, startHunt,
    payToll = 19, buyGoods, exchangeGoods = 40, applyLosses = 60, raftLosses
};

typedef struct {
    unsigned char command, slot, detail;
    long value;
    short extra;
} ModelCommand;

void SendModel(void);

void BroadcastSupplies(unsigned char event, unsigned char slot, short *items, long cents);

void WagonFire(void);

void GatherFruit(Record *party, short slot);

void AbandonedWagon(void);

void BreakPart(void);

void Theft(void);

short deathNotice;

enum { partyGone = 44, doctorSaved = 52, illnessDeath = 54, snakeDeath = 55 };

void RemoveParty(Record *party, short slot);

void MemberDeath(Record *party, short slot, short member, short event);

void Illness(Record *party, short slot);

void RandomEvents(void);

void CheckEmptyWagons(void);

enum { fairWeather = 0, rainWeather = 3, downpour, snowWeather, heavySnow };

void TravelDay(void);

void AdvanceGame(void);

typedef struct {
    Str255 passwordHint;
    unsigned char password[12];
    short network;
    Boolean unknown270;
    unsigned char ticksPerDay, huntTimeIndex;
    unsigned char unknown273[5];
    Boolean journeyEnabled[8];
    Str15 journeyNames[8];
    unsigned char allowWagonTalk, option580, option581, option582;
} ConfigSettings;

ConfigSettings settings;

Boolean CheckWagonRepairs(void);

typedef struct {
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
} Fragment;

Boolean AcceptSender(unsigned char source, short route);

PartyEvent *pendingEvents;

short pendingCount;

Model *incomingGame;

long fragmentSerial[];

Boolean receivedParts[8];

long modelUpdates;

typedef struct {
    unsigned char command, slot;
    short items[supplyCount];
    long cents;
} Purchase;

typedef struct {
    unsigned char command, slot, otherSlot, offered;
    unsigned long quantity;
    unsigned char wanted;
    unsigned long price;
} Trade;

enum { cash = 7, noItem };

enum { dealReady = 1, missingOffer, missingPayment, noRoomForPayment, noRoomForOffer };

typedef struct {
    unsigned short direct, alternate;
} LegLength;

enum { trailStopCount = 18 };

LegLength legMiles[trailStopCount] = {
    {102, 0}, {83, 0}, {119, 0}, {250, 0}, {86, 0}, {190, 0},
    {102, 0}, {57, 125}, {162, 0}, {144, 0}, {57, 0}, {182, 0},
    {114, 0}, {160, 0}, {55, 125}, {120, 0}, {100, 0}
};

unsigned char dayTicks;

short skipTrade;

unsigned char crossingDeath;

void RemoveHandler(unsigned char kind);

typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[supplyCount];
    Str15 gameName;
    Str15 names[5];
} LobbyMessage;

LobbyMessage lobby;

void UpdateLobby(void);

typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

ModelClock *modelClock;

TEHandle modelText;

void QueueAction(ItemAction action);

void CloseAction(ItemAction action);

void SetSessionValue(Ptr value);

pascal void CopyString(const unsigned char *source, unsigned char *destination);
void ReportError(short code, const unsigned char *routine);
DialogPtr OpenDialog(short number);
void SetDefaultButton(DialogPtr dialog, short button, short frame);

unsigned char readRoutine[12] = "\pModelIdle";
unsigned char releaseRoutine[12] = "\pModelIdle";
unsigned char emptyParameter[2] = "\p";

void EndSession(void);

void BeginHunt(void);

void OpenTrail(void);

short SaveJourney(void);

void QuitApplication(void);

void BeginRafting(void);

short demonstration, sessionState;

Model *savedGame;

short crossingActive;

unsigned long DeathAction(ItemHandle item, ItemEvent *event);

unsigned long MessageAction(ItemHandle item, ItemEvent *event);

unsigned long FinalAction(ItemHandle item, ItemEvent *event);

unsigned long EndingAction(ItemHandle item, ItemEvent *event);

unsigned long NoticeAction(ItemHandle item, ItemEvent *event);

#pragma segment Model

/* Active slots contain a valid record index or the empty marker 255. */
Boolean HasOccupation(const Model *model, short occupation)
{
    short i = 0;
    short slot;
    Boolean found = false;
    const Record *record;

    while (i < model->slotCount) {
        slot = model->slots[i];
        if (slot != 255) {
            record = &model->records[slot];
            if (record->occupation == occupation) {
                found = true;
                break;
            }
        }
        ++i;
    }
    return found;
}

/* Clamp all three source counts in place before copying. Even a model
   with no stored records includes space for the first record in the copy. */
void CopyModel(Model *model, Model *copy)
{
    long size;

    if (model->count > maxRecords)
        model->count = maxRecords;
    if (model->slotCount > maxRecords)
        model->slotCount = maxRecords;
    if (model->recordCount > maxRecords)
        model->recordCount = maxRecords;
    if (model->recordCount > 0)
        size = sizeof(Model) - (maxRecords - model->recordCount) * sizeof(Record);
    else
        size = sizeof(Model) - (maxRecords - 1) * sizeof(Record);
    BlockMove((Ptr)model, (Ptr)copy, size);
}

/* Oxen are exempt. Each other supply has a separate chance
   of losing anything from zero through the entire amount on hand. */
void RollSupplyLoss(short chance, Record *party, short *lost)
{
    short i;

    lost[oxen] = 0;
    for (i = 1; i <= food; ++i) {
        if (GameRandom(100) < chance) {
            lost[i] = GameRandom(party->supplies[i] + 1);
            party->supplies[i] -= lost[i];
        } else
            lost[i] = 0;
    }
}

/* Try non-leaders first. The loop retries even when the counter
   reaches zero, then discards the result if the counter is nonpositive. */
short ChoosePartyMember(const Record *party)
{
    short attempts;
    short index;

    if (party->living <= 1)
        return 0;
    attempts = 1000;
    index = 0;
    do {
        index = GameRandom(party->members - 1) + 1;
        --attempts;
    } while (party->healthCondition[index] == dead && attempts >= 0);
    if (attempts <= 0)
        index = 0;
    return index;
}

/* The trail calendar keeps February 29 every fourth year. */
void NextDay(void)
{
    ++game->day;
    if (game->day > monthDays[game->month - 1]) {
        if (game->day != 29 || game->year % 4 != 0) {
            game->day = 1;
            ++game->month;
            if (game->month > 12) {
                game->month = 1;
                ++game->year;
            }
        }
    }
}

/* Each table entry is a chance in 1,000. Rows are trail regions
   and columns run from January to December. */
Boolean RollPrecipitation(void)
{
    return GameRandom(1000) < precipitation[game->weatherZone][game->month - 1];
}

/* Add a 0 to 40 variation to the regional average and divide the
   result into bands 20 units wide. Bands 0 and 1 turn rain into snow. */
short RollTemperature(void)
{
    return (temperatures[game->weatherZone][game->month - 1] + GameRandom(41)) / 20;
}

/* An empty slot is 255. With no occupied slots, callers get that
   sentinel and a pointer to the first record. They check the slot first. */
void ChooseParty(Record **party, short *slot)
{
    unsigned char index;
    unsigned char count;
    unsigned char choices[maxRecords];

    index = 0;
    count = 0;
    while (index < game->slotCount) {
        if (game->slots[index] != 255) {
            choices[count] = index;
            count++;
        }
        ++index;
    }
    if (count) {
        index = GameRandom(count);
        *slot = choices[index];
        *party = &game->records[game->slots[choices[index]]];
    } else {
        *slot = 255;
        *party = game->records;
    }
}

/* Concurrent delays overlap. Only a longer delay changes the schedule. */
void DelayTravel(short days)
{
    if (game->delay < days) {
        game->delay = days;
        game->flags |= trainDelayed;
    }
}

/* A wagon without oxen or a needed spare cannot depart. Shopping,
   hunting and a third flag also block travel. This version tests bit
   six here, although no command below sets it. */
Boolean CheckPartySupplies(void)
{
    short slot;
    short index;
    Record *party;

    for (slot = 0; slot < displayGame->slotCount; ++slot) {
        index = displayGame->slots[slot];
        if (index != 255) {
            party = &displayGame->records[index];
            if (!party->supplies[oxen])
                return true;
            if (party->wagonFlags != 0) {
                if ((party->wagonFlags & wagonShopping)
                    || (party->wagonFlags & wagonBlocked)
                    || (party->wagonFlags & wagonHunting)
                    || ((party->wagonFlags & needOx) && !party->supplies[oxen])
                    || ((party->wagonFlags & needWheel) && !party->supplies[wheels])
                    || ((party->wagonFlags & needAxle) && !party->supplies[axles])
                    || ((party->wagonFlags & needTongue) && !party->supplies[tongues]))
                    return true;
            }
        }
    }
    return false;
}

/* The caller checks for these four river landmarks first. The model
   stores depth in half feet and width in tens of feet. */
void SetRiverDimensions(void)
{
    unsigned char depth;
    unsigned short width;

    switch (game->landmark) {
    case kansasRiver:
        depth = 2;
        width = 600;
        break;
    case bigBlueRiver:
        depth = 2;
        width = 220;
        break;
    case greenRiver:
        depth = 40;
        width = 400;
        break;
    case snakeRiver:
        depth = 12;
        width = 1000;
        break;
    }
    game->depthHalfFeet = depth + game->totalRain / 25;
    game->widthTensOfFeet = (width + game->totalRain * 3 / 20) / 10;
}

/* Events without extra detail still use all six bytes. The original
   sender leaves the last byte untouched. */
void BroadcastTrailEvent(unsigned char event)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), true);
}

/* Send all journals the date and event. For arrivals, the detail byte
   holds the landmark number, counting from one. */
void BroadcastEventDetail(unsigned char event, unsigned char detail)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.detail = detail;
    SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), true);
}

/* Five bits identify the party slot and three identify the member. */
void BroadcastPartyEvent(unsigned char event, unsigned char slot,
                         unsigned char member, Boolean flag)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.detail = slot | (member << 5);
    SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), flag);
}

/* ModelIdle dispatches these six-byte events. The final two words
   can carry a player number and route for a save request. */
void SendPartyEvent(unsigned char recipient, short route, unsigned char kind,
                    unsigned char detail, short first, short second)
{
    PartyEvent message;

    message.kind = kind;
    message.detail = detail;
    message.first = first;
    message.second = second;
    SendMessage(eventPacket, recipient, route, &message, sizeof(message), true);
}

void SnowboundWagon(void)
{
    DelayTravel(GameRandom(10) + 1);
    BroadcastTrailEvent(snowboundWagon);
}

void LoseTrail(void)
{
    DelayTravel(GameRandom(5) + 1);
    if (GameRandom(2)) {
        BroadcastTrailEvent(lostTrail);
    } else {
        BroadcastTrailEvent(wrongTrail);
    }
}

void FindFood(Record *party, short slot)
{
    party->supplies[food] += 30;
    BroadcastPartyEvent(findFood, slot, 0, true);
}

/* The train loses one to three days searching for the ox.
   The wagon keeps its full team. */
void OxWanders(void)
{
    short slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot == 255)
        return;
    DelayTravel(GameRandom(3) + 1);
    BroadcastPartyEvent(oxWanders, slot, 0, true);
}

/* Searching for a lost traveler delays the train. The member stays
   on the roster and the journal records whom the party searched for. */
void LoseMember(void)
{
    short slot;
    short member;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot == 255)
        return;
    member = ChoosePartyMember(party);
    DelayTravel(GameRandom(5) + 1);
    BroadcastPartyEvent(lostMember, slot, member, true);
}

/* A bite replaces the current condition. It can extend recovery to
   9 through 11 days but never shortens an existing recovery period. */
void SnakeBite(void)
{
    short slot;
    short member, days;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot == 255)
        return;
    member = ChoosePartyMember(party);
    party->healthCondition[member] = snakeBiteCondition;
    days = GameRandom(3) + 9;
    if (party->recoveryDays[member] < days)
        party->recoveryDays[member] = days;
    BroadcastPartyEvent(snakeBite, slot, member, true);
}

/* The two fracture codes also select consecutive journal entries.
   Both take at least four weeks to heal. */
void BrokenLimb(void)
{
    short slot;
    short member, days;
    short injury;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot == 255)
        return;
    member = ChoosePartyMember(party);
    injury = armFracture + GameRandom(2);
    party->healthCondition[member] = injury;
    days = GameRandom(5) + 28;
    if (party->recoveryDays[member] < days)
        party->recoveryDays[member] = days;
    BroadcastPartyEvent(brokenArm + injury, slot, member, true);
}

/* A rough stretch adds a health penalty to every occupied wagon.
   An impassable stretch delays the whole train for 1 to 10 days. */
void RoughTrail(void)
{
    short index;
    short slot;

    if (GameRandom(2)) {
        for (slot = 0; slot < game->slotCount; ++slot) {
            index = game->slots[slot];
            if (index != 255)
                game->records[index].dailyHealthRisk = 10;
        }
        BroadcastTrailEvent(roughTrail);
    } else {
        DelayTravel(GameRandom(10) + 1);
        BroadcastTrailEvent(impassableTrail);
    }
}

/* One roll selects the shortage. The first 40 outcomes report no
   grass. The remaining 60 affect water only if there is no snow.
   Bad water carries twice the health penalty of no water. */
void CheckWaterAndGrass(void)
{
    short penalty;
    short index;
    short slot;

    penalty = GameRandom(100);
    if (penalty < 40) {
        BroadcastTrailEvent(noGrass);
    } else if (game->totalSnow == 0) {
        if (penalty < 60) {
            penalty = 20;
            BroadcastTrailEvent(badWater);
        } else {
            penalty = 10;
            BroadcastTrailEvent(noWater);
        }
        for (slot = 0; slot < game->slotCount; ++slot) {
            index = game->slots[slot];
            if (index != 255)
                game->records[index].dailyHealthRisk = penalty;
        }
    }
}

/* After losing an ox, the parity of the remaining count determines
   which event the party sees. */
void SickOx(void)
{
    short slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255 && party->supplies[oxen] > 0) {
        if (HasOccupation(displayGame, occupationFarmer) && GameRandom(2)) {
            BroadcastPartyEvent(oxSaved, slot, 0, true);
        } else {
            --party->supplies[oxen];
            if (party->supplies[oxen] % 2) {
                BroadcastPartyEvent(sickOx, slot, 0, true);
            } else {
                BroadcastPartyEvent(deadOx, slot, 0, true);
            }
        }
    }
}

/* Past the Snake River, fog can cost a day. Earlier on the trail
   a hail event sets the high bit so TravelDay applies it next time. */
void FogOrHail(void)
{
    if (game->landmark > snakeRiver && game->temperature < 5) {
        if (GameRandom(2)) {
            DelayTravel(1);
            BroadcastTrailEvent(heavyFog);
        }
    } else if (game->landmark <= snakeRiver && game->temperature == 5) {
        BroadcastTrailEvent(hailStorm);

        game->weather = pendingWeather | hailWeather;
    }
}

/* Both storms and blizzards delay travel. The pending weather flag
   lets the next weather update supply the rain or snow amount. */
void SevereWeather(void)
{
    if (game->temperature <= 1) {
        DelayTravel(1);
        BroadcastTrailEvent(blizzard);

        game->weather = pendingWeather | blizzardWeather;
    } else if (game->temperature >= 4) {
        DelayTravel(1);
        BroadcastTrailEvent(severeStorm);

        game->weather = pendingWeather | stormWeather;
    }
}

/* Announce an empty team only once until its flag clears. */
short MinimumOxen(void)
{
    short fewest = 9999;
    short index;
    short slot;
    Record *party;

    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (party->supplies[oxen] < fewest)
                fewest = party->supplies[oxen];
            if (!party->supplies[oxen] && !(party->wagonFlags & needOx)) {
                party->wagonFlags |= needOx;
                game->flags &= ~trainMoving;
                BroadcastPartyEvent(noOxen, slot, 0, true);
            }
        }
    }
    return fewest;
}

/* Send a request from the local wagon to the current host. */
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra)
{
    ModelCommand request;

    request.command = command;
    request.slot = localSlot;
    request.detail = detail;
    request.value = value;
    request.extra = extra;
    SendMessage(commandPacket, displayGame->host, displayGame->hostRoute, &request, sizeof(request), true);
}

/* Broadcast only the occupied portion of the model, with at least one
   record in the packet. CopyModel uses the same size calculation. */
void SendModel(void)
{
    short size;
    /* The host still samples the clock here without using the result. */
    unsigned long start = TickCount();

    if (game->count > maxRecords)
        game->count = maxRecords;
    if (game->slotCount > maxRecords)
        game->slotCount = maxRecords;
    if (game->recordCount > maxRecords)
        game->recordCount = maxRecords;
    if (game->recordCount > 0)
        size = sizeof(Model) - (maxRecords - game->recordCount) * sizeof(Record);
    else
        size = sizeof(Model) - (maxRecords - 1) * sizeof(Record);
    SendMessage(modelPacket, broadcast, 0, game, size, false);
}

/* The four-byte date precedes a 16-byte supply notice. Ammunition
   and food need whole words. The other five quantities fit in bytes. */
void BroadcastSupplies(unsigned char event, unsigned char slot, short *items, long cents)
{
    struct {
        unsigned short year;
        unsigned char month, day, event, slot;
        unsigned char oxen, clothes, wheels, axles;
        short ammunition, food;
        long cents;
        unsigned char tongues;
    } message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.slot = slot;
    message.cents = cents;
    message.oxen = items[oxen];
    message.clothes = items[clothes];
    message.ammunition = items[ammunition];
    message.wheels = items[wheels];
    message.axles = items[axles];
    message.tongues = items[tongues];
    message.food = items[food];
    SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), true);
}

/* Do not post a loss message if every supply roll missed. */
void WagonFire(void)
{
    short lost[supplyCount];
    short i, count, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        RollSupplyLoss(50, party, lost);
        for (i = 1, count = 0; i <= food; ++i) {
            if (lost[i])
                ++count;
        }
        if (count) {
            BroadcastSupplies(wagonFire, slot, lost, 0);
        }
    }
}

/* Fruit adds up to twenty pounds to the wagon's food supply. */
void GatherFruit(Record *party, short slot)
{
    if (party->supplies[food] < supplyLimits[food]) {
        party->supplies[food] += 20;
        if (party->supplies[food] > supplyLimits[food])
            party->supplies[food] = supplyLimits[food];
        BroadcastPartyEvent(wildFruit, slot, 0, true);
    }
}

/* Roll for clothing, ammunition and spare parts independently.
   Report the rolled amounts even if the wagon reaches a limit. */
void AbandonedWagon(void)
{
    short found[supplyCount];
    short i, slot;
    Record *party;

    found[food] = 0;
    found[oxen] = 0;
    ChooseParty(&party, &slot);
    if (slot != 255) {
        for (i = clothes; i <= tongues; ++i) {
            if (GameRandom(2)) {
                if (i == ammunition)
                    found[i] = GameRandom(40) + 20;
                else
                    found[i] = GameRandom(3) + 1;
                party->supplies[i] += found[i];
                if (party->supplies[i] > supplyLimits[i])
                    party->supplies[i] = supplyLimits[i];
            } else
                found[i] = 0;
        }
        BroadcastSupplies(foundWagon, slot, found, 0);
    }
}

/* Try the skilled trades and then a repair before using a spare. */
void BreakPart(void)
{
    unsigned char result;
    short part, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        part = GameRandom(3) + wheels;
        if (GameRandom(2) && HasOccupation(displayGame, occupationBlacksmith)) {
            if (displayGame->count > 1)
                result = blacksmithHelp;
            else
                result = partFixed;
        } else if (GameRandom(2) && HasOccupation(displayGame, occupationCarpenter)) {
            if (displayGame->count > 1)
                result = carpenterHelp;
            else
                result = partFixed;
        } else if (GameRandom(2)) {
            result = partFixed;
        } else if (party->supplies[part] > 0) {
            party->supplies[part]--;
            result = partReplaced;
        } else {
            result = wagonDisabled;
            party->wagonFlags |= needWheel << (part - wheels);
            game->flags &= ~trainMoving;
        }
        BroadcastPartyEvent(result, slot, part, true);
    }
}

/* Take cash only when the chosen supply is missing. For balances up
   to $100 the game rolls in cents and treats the result as dollars,
   so the amount stolen can exceed the available balance. */
void Theft(void)
{
    short lost[supplyCount];
    short i, slot;
    Record *party;
    long cents;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        for (i = 0; i < supplyCount; ++i)
            lost[i] = 0;
        cents = 0;
        i = GameRandom(4);
        if (i > 2)
            i = food;
        if (party->supplies[i] > 0) {
            if (party->supplies[i] > 100)
                lost[i] = GameRandom(100) + 1;
            else
                lost[i] = GameRandom(party->supplies[i]) + 1;
            if (i == oxen) {
                lost[oxen] = (party->supplies[oxen] + lost[oxen] + 1) / 2
                              - (party->supplies[oxen] + 1) / 2;
                if (lost[oxen] & 1)
                    --lost[oxen];
            }
            if (lost[i] > 0) {
                party->supplies[i] -= lost[i];
                BroadcastSupplies(theft, slot, lost, cents);
            }
        } else if (party->cents > 100) {
            if (party->cents > 10000)
                cents = (GameRandom(100) + 1) * 100;
            else
                cents = (GameRandom(party->cents) + 1) * 100;
            party->cents -= cents;
            BroadcastSupplies(theft, slot, lost, cents);
        }
    }
}

/* A departing host transfers control to another wagon. Of the
   remaining remote players, choose the lowest recipient number. */
void RemoveParty(Record *party, short slot)
{
    unsigned char recipient;
    short i, index;
    unsigned char next;
    short route, nextRoute;

    BroadcastPartyEvent(partyGone, slot, 0, true);
    SendPartyEvent(party->recipient, party->route, 9, 0, 0, 0);
    game->slots[slot] = 255;
    party->wagonFlags = 0;
    party->extraFlags = 0;
    recipient = party->recipient;
    route = party->route;
    party->recipient = 255;
    party->route = 0;
    --game->count;
    if (game->count < 2 || game->captain == slot)
        game->captain = 255;
    if (game->host == recipient && game->hostRoute == route) {
        next = 255;
        for (i = 0; i < game->slotCount; ++i) {
            index = game->slots[i];
            if (index != 255 && i != localSlot && game->records[index].recipient < next) {
                next = game->records[index].recipient;
                nextRoute = game->records[index].route;
            }
        }
        if (next != 255) {
            game->host = next;
            game->hostRoute = nextRoute;
            game->flags = trainActive;
            SendModel();
        }
    }
    if (game->count < 1)
        game->flags = trainFinished;
}

/* Removing the final member also removes this wagon from the train. */
void MemberDeath(Record *party, short slot, short member, short event)
{
    short remaining;

    /* The score worsens as it rises. After a death, cap it at
       the beginning of the fourth 35-point health band. */
    if (party->groupHealth > 105)
        party->groupHealth = 105;
    party->healthCondition[member] = dead;
    --party->living;
    remaining = party->living;
    if (!remaining)
        RemoveParty(party, slot);
    else
        BroadcastPartyEvent(event, slot, member, true);
}

/* Condition 255 means healthy. An existing condition can kill.
   A doctor gets a chance to intervene before the death is recorded. */
void Illness(Record *party, short slot)
{
    short cause;
    Boolean doctor;
    short person = ChoosePartyMember(party);
    short illness;

    doctor = HasOccupation(displayGame, occupationDoctor);
    illness = party->healthCondition[person];
    cause = illnessDeath;
    if (illness == snakeBiteCondition)
        cause = snakeDeath;
    else if (illness > 3 && illness < 8)
        cause = illness + 52;
    party->dailyHealthRisk = 20;
    if (illness != healthyMember) {
        if (!doctor) {
            MemberDeath(party, slot, person, cause);
            deathNotice = 1;
            SendPartyEvent(broadcast, 0, 13, 0, 0, 0);
        } else {
            short odds;

            /* A doctor can save the patient on a roll of zero. Fractures
               use two outcomes and other conditions use three. */
            if (illness < 2)
                odds = 2;
            else
                odds = 3;
            if (!GameRandom(odds))
                BroadcastPartyEvent(doctorSaved, slot, person, true);
            else {
                MemberDeath(party, slot, person, cause);
                deathNotice = 1;
                SendPartyEvent(broadcast, 0, 13, 0, 0, 0);
            }
        }
    } else {
        party->healthCondition[person] = GameRandom(6) + 3;
        party->recoveryDays[person] = GameRandom(3) + 9;
        BroadcastPartyEvent(34 + party->healthCondition[person], slot, person, true);
    }
}

/* Apply weather and party incidents first. Breakdowns, sick oxen
   and fractures then compete for a single train-wide event. */
void RandomEvents(void)
{
    short slot, index;
    Record *party;

    if (game->count == 0)
        return;
    if (game->totalSnow > 3000)
        SnowboundWagon();
    if (game->temperature >= 3 && GameRandom(100) < 4)
        SnakeBite();
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (GameRandom(100) < party->groupHealth / 15 + 1)
                Illness(party, slot);
            if (party->supplies[food] == 0 && GameRandom(100) < 5)
                FindFood(party, slot);
            if (game->month >= 5 && game->month <= 9 && GameRandom(100) < 4)
                GatherFruit(party, slot);
        }
    }
    if (game->weather == downpour || game->weather == heavySnow
        || (game->temperature <= 1 && GameRandom(100) < 15))
        SevereWeather();
    if (GameRandom(100) < 6)
        FogOrHail();
    /* Reuse the completed loop index for the breakdown roll. */
    slot = GameRandom(100);
    if ((game->landmark > snakeRiver && slot < 7)
        || (game->landmark <= snakeRiver && slot < 4)) {
        switch (GameRandom(3)) {
        case 0:
            BreakPart();
            break;
        case 1:
            SickOx();
            break;
        case 2:
            BrokenLimb();
            break;
        }
    }
    if (GameRandom(100) < 2)
        LoseTrail();
    if (game->landmark > snakeRiver && GameRandom(100) < 5)
        RoughTrail();
    if (!GameRandom(100)) {
        switch (GameRandom(3)) {
        case 0: WagonFire(); break;
        case 1: OxWanders(); break;
        case 2: LoseMember(); break;
        }
    }
    switch (GameRandom(100)) {
    case 0: AbandonedWagon(); break;
    case 1: Theft(); break;
    }
    if (game->totalRain == 0 && GameRandom(2))
        CheckWaterAndGrass();
}

/* Sum the supplies and cash of the whole train in a single word.
   When the sum is zero, remove occupied slots in reverse order. */
void CheckEmptyWagons(void)
{
    short item, slot, index;
    unsigned short sum;
    Record *party;

    sum = 0;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            for (item = 0; item < supplyCount; ++item) {
                sum += party->supplies[item];
            }
            sum += party->cents;
        }
    }
    if (!sum) {
        for (slot = game->slotCount - 1; slot >= 0; --slot) {
            index = game->slots[slot];
            if (index != 255) {
                party = &game->records[index];
                RemoveParty(party, slot);
            }
        }
    }
}

/* Apply today's weather, rations, health changes and mileage.
   The calculation assumes at least one occupied slot and a living
   traveler in each active party. */
void TravelDay(void)
{
    short member, slot, sick, clothingRisk;
    Record *party;
    short index;
    struct {
        unsigned short year;
        unsigned char month, day, event, recipient, slot, item;
        long quantity, balance;
    } message;
    short team, foodRisk, paceRisk, temperatureRisk;
    Boolean resting;
    short miles;

    CheckEmptyWagons();

    /* Delay and rest have independent countdowns. Remember whether today
       started as a rest day even if this update clears the flag. */
    if (game->flags & trainDelayed) {
        if (game->delay == 0)
            game->flags &= ~trainDelayed;
        else
            --game->delay;
    }
    resting = game->flags & trainResting;
    if (resting) {
        if (game->restDays == 0)
            game->flags &= ~trainResting;
        else
            --game->restDays;
    }

    /* A pending event overrides the direct weather draw. */
    if (game->weather & pendingWeather) {
        game->weather &= ~pendingWeather;
        switch (game->weather) {
        case stormWeather:
            game->rain = 100;
            break;
        case blizzardWeather:
            game->snow = 800;
            break;
        case hailWeather:
            game->rain = 50;
            break;
        }
    } else if (game->weather >= stormWeather || GameRandom(2)) {
        game->weather = fairWeather + GameRandom(3);
        game->temperature = RollTemperature();
        if (RollPrecipitation()) {
            /* Use the temperature band, after division by twenty. */
            if (game->temperature <= 1) {
                if (GameRandom(10) < 3) {
                    game->weather = heavySnow;
                    game->snow = 640;
                } else {
                    game->weather = snowWeather;
                    game->snow = 160;
                }
            } else {
                if (GameRandom(10) < 3) {
                    game->weather = downpour;
                    game->rain = 80;
                } else {
                    game->weather = rainWeather;
                    game->rain = 20;
                }
            }
        } else {
            game->rain = 0;
            game->snow = 0;
        }
    }

    /* A dry roll clears both inputs. A new fall updates only its own
       input. Keep 90 percent of the old rain and 97 percent of the
       old snow, rounded down, then add today's amounts. */
    game->totalRain = game->totalRain * 9 / 10 + game->rain;
    game->totalSnow = game->totalSnow * 97 / 100 + game->snow;
    if (game->totalSnow > 0 && (game->temperature >= 3 || game->weather == downpour)) {
        /* A thaw always adds 50. Only a thin snowpack is cleared. */
        game->totalRain += 50;
        if (game->totalSnow < 500)
            game->totalSnow = 0;
    }

    /* Rest (4) and delay (8) both remove the pace penalty. Bad
       weather still adds to the daily risk. */
    if (!(game->flags & (trainResting | trainDelayed)))
        paceRisk = (game->pace + 1) * 2;
    else
        paceRisk = 0;
    if (game->weather >= rainWeather) {
        ++paceRisk;
        if (game->weather >= snowWeather)
            ++paceRisk;
    }

    /* The whole train moves together. Use its smallest team of oxen
       to limit the day's mileage. */
    team = 1000;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (party->supplies[oxen] < team)
                team = party->supplies[oxen];
            /* Trade requests expire after their countdown. */
            if (party->requestedItem != 255) {
                --party->tradeDays;
                if (party->tradeDays == 0) {
                    message.year = game->year;
                    message.month = game->month;
                    message.day = game->day;
                    message.event = 70;
                    message.recipient = 255;
                    message.slot = slot;
                    message.item = party->requestedItem;
                    message.quantity = party->quantity;
                    message.balance = 0;
                    SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), true);
                    party->requestedItem = 255;
                }
            }

            /* Count a sick traveler even on the last day of recovery. */
            sick = 0;
            if (party->groupHealth > 139)
                party->groupHealth = 139;
            for (member = 0; member < party->members; ++member) {
                if (party->healthCondition[member] != healthyMember &&
                    party->healthCondition[member] != dead) {
                    sick++;
                    --party->recoveryDays[member];
                    if (party->recoveryDays[member] == 0) {
                        party->healthCondition[member] = healthyMember;
                        BroadcastPartyEvent(36, slot, member, true);
                    }
                }
            }

            /* Temperature bands 2 and 3 are comfortable. Each step beyond
               them adds one risk point. Clothing offsets the cold separately. */
            if (game->temperature < 3)
                temperatureRisk = 2 - game->temperature;
            else
                temperatureRisk = game->temperature - 3;
            if (party->living > 0)
                clothingRisk = 5 - game->temperature * 2
                             - party->supplies[clothes] / party->living;
            if (clothingRisk < 0)
                clothingRisk = 0;
            if (party->supplies[food] > 0)
                foodRisk = party->rations * 2;
            else
                foodRisk = 16;
            party->shortageCarryover = (party->shortageCarryover - 1) / 2;
            if (clothingRisk >= 1 || party->supplies[food] <= 0)
                ++party->shortageCarryover;
            /* Shortages of clothing or food can affect later days. The
               event penalty applies only to this update. */
            party->groupHealth = party->groupHealth * 9 / 10 + temperatureRisk
                               + clothingRisk + foodRisk + paceRisk + party->shortageCarryover
                               + sick + party->dailyHealthRisk;

            /* Each living traveler eats three pounds a day at full
               rations. Settings 1 and 2 cut that to two pounds and one. */
            party->supplies[food] -= party->living * (3 - party->rations);
            if (party->supplies[food] < 0)
                party->supplies[food] = 0;

            /* The status panel divides by 35 to select one of four
               health descriptions. Scores over 139 trigger illness
               before returning to the top of the worst band. */
            if (party->groupHealth > 139) {
                Illness(party, slot);
                party->groupHealth = 139;
            }
            party->dailyHealthRisk = 0;
        }
    }

    if (!(game->flags & trainDelayed) && game->flags & trainMoving && !(game->flags & trainResting)) {
        unsigned short snowFactor;
        short normalMiles;

        /* At 4000 units of snow the train should stop. The subtraction
           goes into an unsigned word, so the negative test cannot help
           if snow exceeds that threshold. */
        if ((snowFactor = 4000 - game->totalSnow) < 0)
            snowFactor = 0;
        if (team > 8)
            team = 8;
        /* The mileage calculation keeps the last occupied party's sick count. */
        sick = 10 - sick;
        if (game->landmark < 5)
            normalMiles = 20;
        else
            normalMiles = 12;

        /* Scale the base distance by the team, pace, health and snow.
           The divisor is 8 oxen x 2 pace units x 10 health x 4000. */
        miles = team * normalMiles * (game->pace + 2) * sick * snowFactor / 640000;

        /* Finish the leg today if the distance left is less than
           today's mileage plus a tenth, rounded down. */
        if (miles * 11 / 10 > game->milesLeft)
            miles = game->milesLeft;
        game->totalMiles += miles;
        game->milesLeft -= miles;
        game->milesToday = miles;
        if (game->milesLeft == 0) {
            game->flags &= ~trainMoving;
            if (game->landmark == 16) {
                SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                game->flags = trainFinished;
                SendModel();
            } else {
                if (game->landmark == kansasRiver || game->landmark == bigBlueRiver
                    || game->landmark == greenRiver || game->landmark == snakeRiver)
                    SetRiverDimensions();
                if (!resting)
                    BroadcastEventDetail(45, game->landmark + 1);
            }
        }
    }
}

/* A stop with no miles remaining advances the date only while
   resting. Delays and rests suppress random incidents. */
void AdvanceGame(void)
{
    if (!MinimumOxen())
        game->flags &= ~trainMoving;
    if (game->milesLeft == 0) {
        game->flags &= ~trainMoving;
        if (!(game->flags & trainResting))
            return;
    }
    NextDay();
    if (!(game->flags & (trainResting | trainDelayed)))
        RandomEvents();
    TravelDay();
}

/* Copy the departure settings into the model. Initialize all
   32 records, including unused ones. Month and day come from setup. */
void InitTravel(void)
{
    short member, slot;
    Record *party;

    game->ticksPerDay = settings.ticksPerDay;
    game->option580 = settings.option580;
    game->option581 = settings.option581;
    game->option582 = settings.option582;
    game->huntTimeIndex = settings.huntTimeIndex;
    game->allowWagonTalk = settings.allowWagonTalk;
    game->host = sender;
    game->hostRoute = senderRoute;
    game->pauseSlot = 255;
    game->year = 1848;
    game->startMonth = game->month;
    game->startDay = game->day;
    game->pace = 0;
    game->restDays = 0;
    game->delay = 0;
    game->recordCount = game->slotCount = game->count;
    game->captain = 255;
    game->widthTensOfFeet = 0;
    game->depthHalfFeet = 0;
    game->weatherZone = 0;
    game->weather = fairWeather + GameRandom(3);
    game->temperature = RollTemperature();
    /* The game clears totalSnow twice, on either side of totalRain. */
    game->totalSnow = 0;
    game->totalRain = 0;
    game->totalSnow = 0;
    game->snow = 0;
    game->rain = 0;
    game->landmark = -1;
    game->milesLeft = 0;
    game->legLength = 0;
    game->milesToday = 0;
    game->totalMiles = 0;
    game->routeChoice = 0;
    party = game->records;
    for (slot = 0; slot < maxRecords; ++slot, ++party) {
        game->slots[slot] = slot;
        party->wagonFlags = 0;
        party->extraFlags = 0;
        party->rations = 0;
        party->members = party->living;
        party->groupHealth = 0;
        party->shortageCarryover = 0;
        party->dailyHealthRisk = 0;
        for (member = 0; member < 5; ++member) {
            party->healthCondition[member] = healthyMember;
            party->recoveryDays[member] = 0;
        }
        party->requestedItem = 255;
    }
}

/* Use spares to repair damage in each wagon. Broadcast the first
   wagon that still blocks travel and stop scanning at that point. */
Boolean CheckWagonRepairs(void)
{
    short reason, slot, index;
    Record *party;
    struct {
        unsigned short year;
        unsigned char month, day, event, slot, reason;
    } message;

    reason = 0;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (!party->supplies[oxen])
                reason = 1;
            else if (party->wagonFlags != 0) {
                if (party->wagonFlags & wagonShopping)
                    reason = 6;
                else if (party->wagonFlags & wagonHunting)
                    reason = 5;
                if (party->wagonFlags & needOx) {
                    if (!party->supplies[oxen])
                        reason = 1;
                    else
                        party->wagonFlags &= ~needOx;
                }
                /* Try all three repairs on this wagon. Each successful repair
                   uses one spare. The last missing part determines the notice. */
                if (party->wagonFlags & needWheel) {
                    if (!party->supplies[wheels])
                        reason = 2;
                    else {
                        party->wagonFlags &= ~needWheel;
                        --party->supplies[wheels];
                    }
                }
                if (party->wagonFlags & needAxle) {
                    if (!party->supplies[axles])
                        reason = 3;
                    else {
                        party->wagonFlags &= ~needAxle;
                        --party->supplies[axles];
                    }
                }
                if (party->wagonFlags & needTongue) {
                    if (!party->supplies[tongues])
                        reason = 4;
                    else {
                        party->wagonFlags &= ~needTongue;
                        --party->supplies[tongues];
                    }
                }
            }
            /* JournalDecision decodes event 110 using the wagon slot and
               the reason code from this scan. */
            if (reason) {
                message.year = game->year;
                message.month = game->month;
                message.day = game->day;
                message.event = 110;
                message.slot = slot;
                message.reason = reason;
                SendMessage(journalPacket, broadcast, 0, &message, sizeof(message), true);
                return true;
            }
        }
    }
    return false;
}

/* Every packet handler passes the sender and route. This edition
   accepts every sender, so suppress MPW warnings for both parameters. */
Boolean AcceptSender(unsigned char source, short route)
{
#pragma unused(source,route)
    return true;
}

/* Queue a six-byte event in the first empty slot. A full queue
   discards the event without changing the pending count. */
void ReceiveEvent(Ptr bytes)
{
    PartyEvent *event;
    short i;
    Fragment *message;

    if (displayGame->flags != 0) {
        message = (Fragment *)bytes;
        if (!AcceptSender(message->source, message->sourceRoute))
            return;
        event = (PartyEvent *)(bytes + sizeof(Fragment));
        for (i = 0; i < eventCount; ++i) {
            if (pendingEvents[i].kind == 0) {
                pendingEvents[i] = *event;
                ++pendingCount;
                break;
            }
        }
    }
}

/* Part numbers start at one and select fixed slots in the incoming
   model. Wait for all the parts, then check that serial numbers
   never decrease in part order. The game assumes valid part numbers
   and lengths. */
void ReceiveModel(Ptr bytes)
{
    Fragment *message;
    unsigned char part;
    unsigned char ready;
    unsigned char count, host;
    short route;

    if (displayGame->flags != 0) {
        message = (Fragment *)bytes;
        part = message->part - 1;
        receivedParts[part] = true;
        fragmentSerial[part] = message->serial;
        /* QueueMessage includes the 16-byte header in length. Copy
           only the payload, up to 570 bytes in each slot. */
        BlockMove(bytes + sizeof(Fragment), (Ptr)incomingGame + part * maxPayload,
                  message->length - sizeof(Fragment));

        for (part = 0; part < message->fragments; ++part) {
            ready = receivedParts[part];
            if (!ready)
                break;
        }
        if (ready) {
            for (part = 1; part < message->fragments; ++part) {
                if (fragmentSerial[part] < fragmentSerial[part - 1])
                    return;
            }

            /* The old wagon count and host address are read before the
               copy. This routine discards the saved values. */
            count = displayGame->count;
            host = displayGame->host;
            route = displayGame->hostRoute;
            if (incomingGame->flags == trainFinished) {
                if (!AcceptSender(message->source, message->sourceRoute))
                    return;
                incomingGame->flags = 0;
                for (part = 0; part < 8; ++part)
                    receivedParts[part] = false;
                CopyModel(incomingGame, displayGame);
            } else {
                CopyModel(incomingGame, displayGame);
                ++modelUpdates;
                for (part = 0; part < 8; ++part)
                    receivedParts[part] = false;
            }
        }
    }
}

/* A type 2 packet carries a model command from a wagon. The command
   byte determines which payload layout follows the common header.
   This code assumes the original game's valid slots and item indices. */
void ReceiveCommand(Ptr bytes)
{
    Fragment *header;
    ModelCommand *request;
    Record *party, *other;
    Crossing *loss;
    PartyEvent event;
    unsigned char number;
    short i, index, drowned;
    Boolean lost;

    if (game->flags == 0)
        return;
    header = (Fragment *)bytes;
    if (!AcceptSender(header->source, header->sourceRoute))
        return;
    request = (ModelCommand *)(bytes + sizeof(Fragment));

    /* A trade first selects the other party by slot. */
    if (request->command == exchangeGoods)
        number = game->slots[request->detail];
    else
        number = game->slots[request->slot];
    party = &game->records[number];

    switch (request->command) {
    case setRations:
        party->rations = request->detail;
        break;
    case seekTrade:
        party->requestedItem = request->detail;
        party->quantity = request->value;
        /* TravelDay withdraws an unfilled request after three weeks. */
        party->tradeDays = 21;
        break;
    case setPace:
        game->pace = request->detail;
        break;
    case restTrain:
        game->restDays = request->detail;
        game->flags |= trainResting;
        break;
    case buyGoods: {  /* Apply the signed changes from a purchase. */
        Purchase *purchase;

        purchase = (Purchase *)request;
        for (i = 0; i < supplyCount; ++i) {
            party->supplies[i] += purchase->items[i];
        }
        party->cents += purchase->cents;
        if (party->cents < 0)
            party->cents = 0;
        CheckEmptyWagons();
        break;
    }
    case stopTrain:
        game->flags &= ~trainMoving;
        break;
    case resumeTrain:
        /* The two alternate routes each bypass a stop. The route bits
           only apply on arrival at the start of that leg. */
        if (!CheckWagonRepairs()) {
            game->routeChoice = request->detail;
            if (game->milesLeft == 0) {
                ++game->landmark;
                if ((game->landmark == 7 && (game->routeChoice & 1))
                    || (game->landmark == 14 && (game->routeChoice & 2))) {
                    game->legLength = game->milesLeft = legMiles[game->landmark].alternate;
                    ++game->landmark;
                } else
                    game->legLength = game->milesLeft = legMiles[game->landmark].direct;
            }
            game->flags |= trainMoving;
            dayTicks = 0;
        } else if (game->milesLeft == 0 && (game->landmark == kansasRiver
                   || game->landmark == bigBlueRiver || game->landmark == greenRiver
                   || game->landmark == snakeRiver)) {
            ++game->landmark;
            game->legLength = game->milesLeft = legMiles[game->landmark].direct;
        }
        break;
    case startHunt:  /* Suspend movement during a hunt. */
        party->wagonFlags |= wagonHunting;
        game->flags &= ~trainMoving;
        break;
    case reportHunt:   /* Bring back fresh meat and charge for ammunition. */
        party->wagonFlags &= ~wagonHunting;
        party->supplies[food] += request->detail;
        party->supplies[ammunition] -= request->value;
        if (!CountFlags(game, -1, wagonHunting, 0)) {
            ++game->restDays;
            game->flags |= trainResting;
        }
        break;
    case enterStore:
        party->wagonFlags |= wagonShopping;
        break;
    case leaveStore:
        party->wagonFlags &= ~wagonShopping;
        break;
    case 9:  /* Reserved command with no action. */
        break;
    case exchangeGoods:
        /* Validate the offer and the other party's capacity before
           taking payment. Oxen are traded in pairs. The loop index
           doubles as the result code during this command. */
        if (!skipTrade) {
            Trade *trade;

            trade = (Trade *)request;
            other = party;
            party = &game->records[game->slots[trade->slot]];
            i = dealReady;
            switch (trade->offered) {
            case cash:
                if (party->cents < trade->quantity)
                    i = missingOffer;
                break;
            case oxen:
                if (party->supplies[oxen] < trade->quantity * 2)
                    i = missingOffer;
                else if (other->supplies[oxen] + trade->quantity * 2 > supplyLimits[oxen])
                    i = noRoomForOffer;
                break;
            case noItem:
                break;
            default:
                if (party->supplies[trade->offered] < trade->quantity)
                    i = missingOffer;
                else if (other->supplies[trade->offered] + trade->quantity
                         > supplyLimits[trade->offered])
                    i = noRoomForOffer;
                break;
            }
            if (i == dealReady) {
                switch (trade->wanted) {
                case cash:
                    if (other->cents < trade->price)
                        i = missingPayment;
                    else {
                        other->cents -= trade->price;
                        party->cents += trade->price;
                    }
                    break;
                case oxen:
                    if (other->supplies[oxen] < trade->price * 2)
                        i = missingPayment;
                    else if (party->supplies[oxen] + trade->price * 2 > supplyLimits[oxen])
                        i = noRoomForPayment;
                    else {
                        other->supplies[oxen] -= trade->price * 2;
                        party->supplies[oxen] += trade->price * 2;
                    }
                    break;
                case noItem:
                    break;
                default:
                    if (other->supplies[trade->wanted] < trade->price)
                        i = missingPayment;
                    else if (party->supplies[trade->wanted] + trade->price
                             > supplyLimits[trade->wanted])
                        i = noRoomForPayment;
                    else {
                        other->supplies[trade->wanted] -= trade->price;
                        party->supplies[trade->wanted] += trade->price;
                    }
                    break;
                }
                if (i == dealReady) {
                    switch (trade->offered) {
                    case cash:
                        party->cents -= trade->quantity;
                        other->cents += trade->quantity;
                        break;
                    case oxen:
                        party->supplies[oxen] -= trade->quantity * 2;
                        other->supplies[oxen] += trade->quantity * 2;
                        break;
                    case noItem:
                        break;
                    default:
                        party->supplies[trade->offered] -= trade->quantity;
                        other->supplies[trade->offered] += trade->quantity;
                        break;
                    }
                    if (other->requestedItem == trade->offered)
                        other->requestedItem = 255;
                }
            }
        } else
            skipTrade = 0;
        break;
    case 17:
        party->extraFlags |= 16;
        break;
    case 18:
        party->extraFlags &= ~16;
        break;
    case enterCrossing:
        /* Each wagon enters the crossing. Only the local slot changes
           the active landmark and stops the travel clock. */
        party->extraFlags |= 2;
        deathNotice = 0;
        crossingDeath = false;
        if (request->slot == localSlot) {
            crossingDeath = false;
            dayTicks = 0;
            ++game->landmark;
            game->legLength = game->milesLeft = legMiles[game->landmark].direct;
            game->flags &= ~trainMoving;
        }
        break;
    case startRaft:
        party->extraFlags |= 1;
        break;
    case requestPause:
        /* The first pause request chooses a slot. Later requests get
           the same answer until the last participant resumes. */
        game->flags &= ~trainMoving;
        if (game->pauseSlot != 255)
            SendPartyEvent((unsigned char)request->value, request->extra, 11, game->pauseSlot, 0, 0);
        else {
            if (request->detail != 255)
                game->pauseSlot = request->detail;
            else
                game->pauseSlot = request->slot;
            SendPartyEvent(broadcast, 0, 11, game->pauseSlot, 1, 0);
        }
        break;
    case pauseWagon:
        party->wagonFlags |= wagonPaused;
        break;
    case unpauseWagon:
        party->wagonFlags &= ~wagonPaused;
        if (!CountFlags(game, -1, wagonPaused, 0))
            game->pauseSlot = 255;
        SendPartyEvent(party->recipient, party->route, 12, 0, 0, 0);
        if (game->option581 == 2 && game->pauseSlot == 255)
            game->option581 = 1;
        break;
    case applyLosses: {
        /* A river crossing reports all deaths together. Wait for the
           last wagon before resuming travel or announcing deaths. */

        party->extraFlags &= ~8;
        party->extraFlags &= ~2;
        game->flags &= ~trainCrossing;
        loss = (Crossing *)request;
        for (i = 0, lost = false; i < supplyCount; ++i) {
            if (party->supplies[i] > loss->lost[i])
                party->supplies[i] -= loss->lost[i];
            else
                party->supplies[i] = 0;
            if (loss->lost[i])
                lost = true;
        }
        if (lost)
            BroadcastSupplies(66, request->slot, loss->lost, 0);
        for (i = 0, drowned = 0; i < 5; ++i) {
            if (loss->drowned[i] && party->healthCondition[i] != dead) {
                party->healthCondition[i] = dead;
                ++drowned;
                --party->living;
            }
        }
        if (drowned) {
            if (party->living == 0)
                RemoveParty(party, request->slot);
            deathNotice = 1;
            crossingDeath = true;
        }
        if (!CountFlags(game, -1, 0, 2)) {
            if (crossingDeath) {
                /* This event uses only the first byte. */
                event.kind = 13;
                SendMessage(eventPacket, broadcast, 0, &event, sizeof(event), false);
                crossingDeath = false;
            } else
                game->flags |= trainMoving;
        }
        break;
    }
    case raftLosses: {
        /* This loss report instead calls MemberDeath for each victim. */

        party->extraFlags &= ~1;
        loss = (Crossing *)request;
        lost = false;
        for (i = 0; i < supplyCount; ++i) {
            if (party->supplies[i] > loss->lost[i])
                party->supplies[i] -= loss->lost[i];
            else
                party->supplies[i] = 0;
            if (loss->lost[i])
                lost = true;
        }
        if (lost)
            BroadcastSupplies(66, request->slot, loss->lost, 0);
        for (i = 0; i < 5; ++i) {
            if (loss->drowned[i] && party->healthCondition[i] != dead)
                MemberDeath(party, request->slot, i, 53);
        }
        break;
    }
    case readyToCross:
        party->extraFlags |= 8;
        break;
    case payToll: {
        /* Charge every wagon five dollars if possible. The fallback
           chooses the first available item in this exact order.
           A positive food supply can lose ten pounds even below ten. */

        for (i = 0; i < game->slotCount; ++i) {
            index = game->slots[i];
            if (index != 255) {
                if (game->records[index].cents >= 500) {
                    game->records[index].cents -= 500;
                    if (game->records[index].cents < 0)
                        game->records[index].cents = 0;
                } else if (game->records[index].supplies[clothes] > 0)
                    --game->records[index].supplies[clothes];
                else if (game->records[index].supplies[tongues] > 0)
                    --game->records[index].supplies[tongues];
                else if (game->records[index].supplies[axles] > 0)
                    --game->records[index].supplies[axles];
                else if (game->records[index].supplies[wheels] > 0)
                    --game->records[index].supplies[wheels];
                else if (game->records[index].supplies[oxen] > 2)
                    game->records[index].supplies[oxen] -= 2;
                else if (game->records[index].supplies[food] > 0)
                    game->records[index].supplies[food] -= 10;
            }
        }
        break;
    }
    }
}

/* Remove the handlers for model snapshots, commands and party
   events. Remove the retrace task before freeing the clock. */
void CloseModel(void)
{
    RemoveHandler(modelPacket);
    RemoveHandler(commandPacket);
    RemoveHandler(eventPacket);
    if (modelClock) {
        VRemove((QElemPtr)&modelClock->task);
        DisposPtr((Ptr)modelClock);
    }
    if (incomingGame)
        DisposPtr((Ptr)incomingGame);
    if (pendingEvents)
        DisposPtr((Ptr)pendingEvents);
    if (modelText) {
        TEDispose(modelText);
        modelText = 0;
    }
}

/* Repeat every 75 vertical retraces. The lobby runs even when
   the trail model is idle. During travel the selected speed sets
   how many calls to wait between game days. */
void AdvanceClock(VBLTask *task)
{
    short slot, occupied;

    task->vblCount = modelInterval;
    if (lobby.status != 0)
        UpdateLobby();
    if (game->flags != 0) {
        /* The tally is still computed but no longer affects the clock. */
        for (slot = 0, occupied = 0; slot < game->slotCount; ++slot)
            if (game->slots[slot] != 255)
                ++occupied;
        ++dayTicks;
        if (dayTicks >= game->ticksPerDay) {
            if ((!(game->flags & trainCrossing) && (game->flags & trainMoving)) || (game->flags & trainResting)) {
                AdvanceGame();
                dayTicks = 0;
            } else
                --dayTicks;
        }
        SendModel();
        /* This version stops the clock only if both parts of the host
           address changed. A new host on the same route keeps it running. */
        if (game->host != sender && game->hostRoute != senderRoute)
            game->flags = 0;
        if (game->flags == trainFinished)
            game->flags = 0;
    }
}

/* Main calls this empty entry during startup. Reaching it through
   the jump table brings the Model segment into memory. */
void LoadModelSegment(void)
{
}

/* Dispatch session changes on the event loop, outside the timer callback. */
void ModelIdle(void)
{
    short i, error;
    MenuHandle menu;
    Str255 first, contactNumber, last;
    short button;
    Handle resource;
    DialogPtr dialog;

    /* Beyond Fort Kearney, show the demonstration notice and end
       the session. STR# supplies the two parts of the notice, with
       the contact phone number from MECC 0 between them. */
    if (demonstration && sessionState > 1 && displayGame->landmark > 2) {
        GetIndString(first, 2102, 1);
        resource = GetResource('MECC', 0);
        if (!resource) {
            ReportError(ResError(), readRoutine);
            return;
        }
        CopyString((unsigned char *)&(*resource)[16], contactNumber);
        ReleaseResource(resource);
        error = ResError();
        if (error != 0)
            ReportError(error, releaseRoutine);
        DisposHandle(resource);
        GetIndString(last, 2102, 2);
        ParamText(first, contactNumber, last, emptyParameter);
        dialog = OpenDialog(2106);
        SetDefaultButton(dialog, 2, 3);
        ModalDialog(0, &button);
        DisposDialog(dialog);
        EndSession();
    }

    /* Consume each nonempty slot once, including unrecognized kinds. */
    if (pendingCount > 0) {
        for (i = 0; i < eventCount; ++i) {
            if (pendingEvents[i].kind != 0) {
                switch (pendingEvents[i].kind) {
                case 1:
                    BeginHunt();
                    break;
                case 3:
                    /* Set the departure date in both copies of the game. */
                    game->month = pendingEvents[i].detail;
                    if (game->month == 3)
                        game->totalSnow = GameRandom(1200);
                    game->totalRain = (8 - game->month) * 100 + GameRandom(100);
                    game->weather = 0;
                    game->temperature = RollTemperature();
                    displayGame->startMonth = displayGame->month = game->startMonth = game->month;
                    game->day = pendingEvents[i].first;
                    displayGame->startDay = displayGame->day = game->startDay = game->day;
                    sessionState = 2;
                    menu = GetMHandle(1001);
                    EnableItem(menu, 4);
                    EnableItem(menu, 2);
                    EnableItem(menu, 6);
                    EnableItem(menu, 7);
                    if (displayGame->host == sender && displayGame->hostRoute == senderRoute) {
                        /* The host check has no action here. Version 1.0
                           recorded a timestamp for other players. */
                    }
                    /* Fall through. */
                case 4:
                    OpenTrail();
                    break;
                case 6:
                    sessionState = 0;
                    CloseAction(MessageAction);
                    QueueAction(EndingAction);
                    break;
                /* Exit and Quit name the player who saves. Every player
                   then ends the session or quits the application. */
                case 7:
                    if (pendingEvents[i].first == sender && pendingEvents[i].second == senderRoute)
                        SaveJourney();
                    EndSession();
                    break;
                case 8:
                    if (pendingEvents[i].first == sender && pendingEvents[i].second == senderRoute)
                        SaveJourney();
                    QuitApplication();
                    break;
                case 9:
                    sessionState = 0;
                    displayGame->flags = 0;
                    savedGame->flags = 0;
                    CopyModel(savedGame, displayGame);
                    CloseAction(MessageAction);
                    QueueAction(FinalAction);
                    SetSessionValue(0);
                    break;
                case 10:
                    BeginRafting();
                    break;
                /* The river panel handles deaths during a crossing.
                   Otherwise stop travel and queue the notices here. */
                case 13:
                    deathNotice = 1;
                    game->flags &= ~trainMoving;
                    if (!crossingActive) {
                        QueueAction(DeathAction);
                        QueueAction(NoticeAction);
                    }
                    break;
                }
                pendingEvents[i].kind = 0;
                --pendingCount;
            }
        }
    }
}

long fragmentSerial[8];

unsigned short supplyLimits[] = {40, 50, 1980, 3, 3, 3, 2000};
