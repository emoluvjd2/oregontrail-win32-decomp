/* Shared Macintosh CD records, Toolbox types and constants. */
#ifndef OT_APPLICATION_H
#define OT_APPLICATION_H

#include <AppleEvents.h>
#include <Dialogs.h>
#include <Events.h>
#include <Lists.h>
#include <Menus.h>
#include <Memory.h>
#include <QDOffscreen.h>
#include <Resources.h>
#include <Retrace.h>
#include <ToolUtils.h>
#include <Sound.h>
#include <AppleTalk.h>
#include <SegLoad.h>
#include <Desk.h>
#include <StandardFile.h>
#include <Fonts.h>
#include <OSEvents.h>
#include <Scrap.h>
#include <Traps.h>
#include <Palettes.h>
#include <GestaltEqu.h>
#include <Errors.h>

enum { enterKey = 3, backspaceKey = 8, tabKey = 9, returnKey = 13, escapeKey = 27, leftKey = 28, rightKey = 29, upKey = 30, downKey = 31, deleteKey = 127 };

typedef struct {
    ResType type;
    short count;
} ResourceCount;

/* Display translates Macintosh events into messages for the window,
   its panels and their controls. A panel gets openItem twice. First it
   returns the layout and dialog number, then it sets up the controls.
   Only the first suspension and final resumption send notifications.
   Neither notification supplies keyboard modifiers. */
enum { openItem = 1, clickItem, keyItem, drawItem, closeItem, tickItem, activateItem, deactivateItem, suspendEvent, resumeEvent };

/* A click starts with mouse coordinates. A dialog passes its action
   the item number in where.h and the control result in where.v. A key
   carries the original Macintosh event message instead. */
typedef struct {
    short kind;
    union {
        Point where;
        unsigned long message;
    } detail;
    short modifiers;
} ItemEvent;

typedef struct {
    short font, face, mode, size, alignment;
} ItemStyle;

typedef struct Item **ItemHandle;

typedef unsigned long (*ItemAction)(ItemHandle, ItemEvent *);

typedef struct Item {
    short suspendCount;
    short kind;
    Rect bounds;
    ItemAction handle;
    ItemAction action;
    Handle data;
    ItemStyle attributes;
    ItemHandle parent;
    ItemHandle child;
    ItemHandle next;
    ItemHandle previous;
} Item;

/* A negative format selects a QuickDraw pixel map and its own bounds.
   Otherwise the frame stores a direct pointer and an explicit rectangle. */
typedef union {
    PixMapHandle map;
    Ptr data;
} FrameStorage;

typedef struct {
    FrameStorage pixels;
    short format;
    Rect bounds;
} SpriteFrame;

/* The animator takes a 52-byte snapshot before each update.
   Both the old and new rectangles can need repainting. */
typedef struct {
    short visible;
    Point position;
    Rect destination;
    Rect source;
    SpriteFrame image;
    SpriteFrame mask;
    short transferMode;
} SpritePose;

typedef struct SpriteState {
    short kind;
    short changed;
    SpritePose current;
    SpritePose previous;
    short moveTicks;
    short moveDelay;
    short dx, dy;
    Fixed speedX;
    Fixed speedY;
    Fixed x;
    Fixed y;
    short frameTicks;
    short frameDelay;
    short firstFrame;
    short currentFrame;
    short lastFrame;
    SpriteFrame *images;
    SpriteFrame *masks;
    void (*frameProc)(struct SpriteState *);
    unsigned char unknown154[8];
    void (*afterDraw)(struct SpriteState *);
    short stepOrFloor, animalState, animalScale;
    Ptr script;
    long offset;
    unsigned short elapsed, duration;
    Boolean (*commandProc)(short, struct SpriteState *, Boolean);
    unsigned short repetitions;
    short remove;
    struct SpriteState *next;
    struct SpriteState *previousSprite;
} SpriteState;

typedef struct {
    Boolean hasColorQuickDraw;
    Boolean color;
    Rect bounds;
    GWorldPtr world;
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

/* A list contains count entries. Depth zero suppresses image work.
   A negative rowBytes identifies a QuickDraw pixel map. */
typedef struct {
    Handle data;
    PixMapHandle map;
    short rowBytes;
    Rect bounds;
} Image;

typedef struct {
    short monoID, colorID, first;
    short count;
    short depth;
    Image images[1];
} ImageList, **ImageListHandle;

typedef struct {
    short entryIndex;
    short firstLine;
    unsigned char *data;
    Str255 text;
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

/* Occupations follow STR# 3005. The same index selects starting
   cash, the scoring multiplier and help during a trail event. */
enum { occupationBanker, occupationBlacksmith, occupationCarpenter, occupationDoctor, occupationFarmer, occupationMerchant, occupationSaddlemaker, occupationTeacher };

/* The low four bits describe missing supplies. The upper bits record
   activities that can hold up the wagon train. Bit 64 is only tested. */
enum { needOx = 1, needWheel = 2, needAxle = 4, needTongue = 8, wagonHunting = 16, wagonShopping = 32, wagonBlocked = 64, wagonPaused = 128 };

/* Model and Main share a 116-byte record per wagon. Higher groupHealth
   scores mean worse health. Each traveler has a separate condition and
   a count of the days left before recovery. */
typedef struct {
    unsigned char wagonFlags, extraFlags, rations;
    unsigned char occupation;
    unsigned char living;
    unsigned char members;
    Str15 names[4];
    short supplies[8];
    long cents;
    long quantity;
    unsigned char requestedItem, tradeDays;
    unsigned char groupHealth, shortageCarryover, dailyHealthRisk;
    unsigned char healthCondition[5];
    unsigned char recoveryDays[5], unknown109;
    short weight;
    unsigned char recipient, unknown113;
    short route;
} Record;

enum { maxRecords = 32 };

/* These flags describe the whole train. A rest or a delay can run
   while the train is active. A final update tells each player to stop. */
enum { trainActive = 1, trainMoving = 2, trainResting = 4, trainDelayed = 8, trainCrossing = 16, trainFinished = 32 };

typedef struct {
    unsigned short year;
    unsigned char month, day;
    unsigned char pace, flags, delay, restDays;
    unsigned char count;
    unsigned char captain;
    unsigned char slots[maxRecords];
    Str15 leaderNames[maxRecords];
    unsigned char depthHalfFeet, widthTensOfFeet;
    unsigned char weatherZone, weather, temperature, unknown559;
    unsigned short totalRain, totalSnow, rain, snow;
    signed char landmark;
    unsigned char milesLeft;
    short totalMiles;
    unsigned char legLength, milesToday, routeChoice;
    unsigned char recordCount;
    unsigned char slotCount;
    unsigned char startMonth, startDay, ticksPerDay;
    unsigned char option580, option581, option582, huntTimeIndex, allowWagonTalk, pauseSlot;
    unsigned char host, unknown587;
    short hostRoute;
    Str15 gameName;
    Record records[maxRecords];
} Model;

typedef struct {
    GrafPtr port;
    Handle pixels;
} OffscreenPort;

typedef struct {
    short state;
    short iconID;
    Handle mono;
    CIconHandle color;
    Str255 text;
} IconInfo, **IconInfoHandle;

/* Offset 4 counts survivors. Offset 5 includes all members of
   the party, including the leader at index zero. */
/* Mac condition codes differ from Windows. Broken limbs occupy 0 and 1,
   and illnesses occupy 3 through 8. */
enum { snakeBiteCondition = 2, dead = 9, healthyMember = 255 };

typedef struct {
    short id;
    long size;
    unsigned short checksum;
} CodeEntry;

enum { kansasRiver = 0, bigBlueRiver = 1, greenRiver = 8, snakeRiver = 11 };

enum { oxen, clothing, bullets, wheels, axles, tongues, food, freshFood };

enum { packetCount = 16, maxPayload = 570, maxPlayers = 32, broadcast = 255 };

typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    short route;
    long retryAt;
    unsigned char retryCount;
    unsigned char recipients;
    unsigned char acknowledged[maxPlayers];
    unsigned char unknown44[12];
    Ptr completion;
    unsigned char unknown60[12];
    unsigned char socket;
    unsigned char protocol;
    Ptr data;
    unsigned char unknown78[44];
    unsigned char frame[36];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown170, sourceRoute;
    char payload[maxPayload];
} Packet;

typedef struct {
    unsigned short year;
    unsigned char month, day, event, detail;
} DatedEvent;

typedef struct {
    unsigned char kind, detail;
    short first, second;
} PartyEvent;

/* The trail messages in STR# 1501 and 1502 identify the event numbers. */
enum {
    heavyFog,
    hailStorm,
    lostTrail,
    wrongTrail,
    roughTrail,
    impassableTrail,
    snowboundTrain,
    blizzard,
    severeStorm,
    noGrass,
    noWater,
    badWater,
    snowboundWagon,
    dustStorm,
    findFood = 20,
    oxWanders,
    oxSaved,
    sickOx,
    deadOx,
    wildFruit,
    brokenArm,
    brokenLeg,
    lostMember,
    snakeBite,
    noOxen = 35
};

enum { partyNotice = 14 };

enum { stormWeather = 7, blizzardWeather, hailWeather, dustWeather, pendingWeather = 128 };

enum { ford = 1, caulk, ferry, guide, riverHelpButton };
enum { ferryCents = 500, guideClothes = 3, tollCents = 500 };

/* The model records depth in half feet. Floating takes at least
   1.5 feet of water and the ferry needs 2.5 feet. */
enum { minFloatHalfFeet = 3, minFerryHalfFeet = 5 };

enum { safe, swamped, tipped, stuckInMud, wetSupplies };

typedef struct {
    unsigned char command, slot;
    short lost[8];
    unsigned char drowned[5], unused;
} Crossing;

enum { partFixed = 30, carpenterHelp, blacksmithHelp, partReplaced, wagonDisabled, brokenPart = 47, foundWagon = 63, theft, wagonFire, spoiledFood = 69 };

typedef struct {
    unsigned char command, slot, detail;
    long value;
    short extra;
} ModelCommand;

enum { partyGone = 44, doctorSaved = 52, illnessDeath = 54, snakeDeath = 55 };

/* The event selector copies 14 bytes per choice. It marks a
   priority event at byte 1 and uses 255 for no selection. */
typedef struct {
    unsigned char flag, priority, regional, alternateSound;
    short event, selection;
    short second;
    long sound;
} EventChoice;

enum { rainWeather = 3, downpour, snowWeather, heavySnow };

/* Bytes 38..455 of CONF 1000. All eight group names are Str15 values. */
typedef struct {
    Str255 passwordHint;
    unsigned char password[12];
    short network;
    Boolean unknown270;
    unsigned char ticksPerDay, huntTimeIndex;
    unsigned char unknown273[5];
    Boolean journeyEnabled[8];
    struct {
        Str15 bySlot[8];
    } journeyNames;
    unsigned char allowWagonTalk, option580, option581, option582;
} ConfigSettings;

/* Packet.serial begins the 16-byte wire header. Each fragment's
   length includes that header. Part numbers begin at one. */
typedef struct {
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
} Fragment;

typedef struct {
    unsigned char command, slot;
    short items[8];
    long cents;
} Purchase;

typedef struct {
    unsigned char command, slot, otherSlot, offered;
    unsigned long quantity;
    unsigned char wanted;
    unsigned long price;
} Trade;

enum { cash = 8, noItem };

enum { dealReady = 1, missingOffer, missingPayment, noRoomForPayment, noRoomForOffer };

/* The map uses two parallel tables, one for distance in miles and
   the other for steps between landmarks. Both record the ordinary
   route and a possible shortcut. */
typedef struct {
    unsigned short normal, alternate;
} LegLength;

/* Eighteen stops give seventeen legs. Both tables occupy the space
   for eighteen pairs before the next table in the A5 image. The final
   pair stays zero and the route calculations stop at index 16. */
enum { trailStopCount = 18 };

/* Main stores one callback per message kind. The 12 slots are
   packed, so removing an entry moves the last one into its place. */
typedef struct {
    void (*receive)(Ptr);
    unsigned char kind;
} MessageHandler;

/* The startup broadcast has room for one game name and five
   traveler names, each stored as a Pascal string of at most 15 bytes. */
typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[8];
    unsigned char gameName[16], names[5][16];
} LobbyMessage;

typedef struct {
    unsigned char sender, status;
    short route;
    long lastSeen;
    unsigned char name[16], gameName[16];
} LobbyEntry;

/* Init allocates an 18-byte block. The four bytes before the
   VBLTask hold the application's A5 value for the callback. */
typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

enum { maxActions = 24, maxTimers = 16 };

typedef struct {
    unsigned long elapsed, interval;
    ItemHandle item;
} ItemTimer;

/* A panel returns its style in the high word and dialog ID in the low
   word. The low byte of the style indexes displayPanels. The high byte
   is the stacking level. An overlapping panel at the same level closes,
   while one at a lower level waits until the new panel closes. */
#define DIALOG_RESOURCE(style, id) (((unsigned long)(style) << 16) | (id))

enum {
    journalStyle = 0x0006,
    rationsStyle = 0x0101,
    trailStyle = 0x0102,
    mapStyle = 0x0103,
    sceneStyle = 0x0104,
    captionStyle = 0x0105,
    statusStyle = 0x0107,
    continueStyle = 0x0108,
    paceStyle = 0x0109,
    centerStyle = 0x010a,
    riverSingle = 0x010c,
    fullWindowStyle = 0x010d,
    overlayStyle = 0x020d,
    crossingSceneStyle = 0x0304,
    crossingCaptionStyle = 0x0305,
    crossingWaitStyle = 0x030a,
    riverTrain = 0x030c,
    foregroundStyle = 0x030d
};

/* Each Imag or Ima4 resource starts with a count and a run of variable-size records.
   A color record with no table offset supplies a palette for those
   that follow. */
typedef struct {
    long size;
    PixMap map;
} ImageRecord;

/* The trail is drawn with eight HVof resources. Each pair of signed
   bytes moves a two-pixel square one step from its previous position.
   The alternate counts include the legs on either side of a shortcut. */
typedef struct {
    signed char h, v;
} MapStep;

typedef MapStep **MapPath;

enum { firstStretch, greenRiverCutoff, fortBridgerRoute, middleStretch, dallesCutoff, fortWallaWallaRoute, finalAlternate, finalNormal };

typedef struct {
    unsigned char kind, slot;
    Str255 text;
} WagonNote;

/* The original clears these adjacent counters in pairs. The
   middle four record how much was removed by TrimJournal. */
typedef struct {
    unsigned char *firstMessage, *endMessages;
    struct {
        short indexCount, discardedBytes, discardedEntries;
        short discardedLines, previousLine, messageCount;
    } changes;
    short *entryOffsets;
    short totalLines;
    short *entryLines;
    long lastDate;
} JournalState;

typedef struct {
    unsigned char kind, first, second;
} WagonPair;

typedef struct {
    unsigned char kind, detail;
    short year;
    unsigned char month, day;
} DateHeading;

typedef struct {
    unsigned char kind, slot, oxen, clothes, wheels, axles;
    short stock, food, fresh;
    long cents;
    unsigned char tongues;
} SupplyNotice;

typedef struct {
    unsigned char kind, first, second, items;
    long requested, payment;
} TradeNotice;

typedef struct {
    unsigned char kind, slot, choice, reserved;
} Proposal;

typedef struct {
    unsigned char kind, action, choice, reserved;
} Decision;

/* Keep a byte offset and a line number for every eighth journal
   record. The panel displays eight lines and caches nearby entries. */
enum { journalBytes = 10240, pageLines = 8, cacheEntries = 18 };

/* New records can enter the second queue while the first is drained. */
typedef struct {
    unsigned char *start, *next, *limit;
    short dropped;
} JournalQueue;

typedef struct {
    short length;
    long date;
    unsigned char kind, detail;
    long headingDate;
} JournalHeading;

typedef struct {
    unsigned short year;
    unsigned char month, day;
    SupplyNotice supplies;
} DatedSupplies;

/* Scpt records have a one-byte length and opcode. Only movement
   and loop commands use both of the final two words. */
typedef struct {
    unsigned char size, opcode;
    short value;
} ScriptCommand;

typedef struct {
    unsigned char size, opcode;
    unsigned short ticks;
    short x, y;
} ScriptMove;

typedef struct {
    unsigned char size, opcode;
    unsigned short count;
    short unknown;
    unsigned short target;
} ScriptLoop;

enum { divisionSign = -42 }; /* Signed MacRoman character 0xd6 */

/* Each configuration stores two 326-byte tables, one for individual
   scores and one for trains. Each record reserves 27 name characters
   after the length byte, followed by a signed long score. */
typedef struct {
    unsigned char name[28];
    long points;
} ScoreEntry;

typedef struct {
    short count, capacity, unknown4;
    ScoreEntry entries[10];
} ScoreList;

typedef struct {
    Str31 fields[4];
    OSType edition;
} Registration;

typedef struct {
    OSType signature;
    short version;
    Str31 title;
    ConfigSettings settings;
    ScoreList scores[2];
} Configuration;

enum { singleUser, networkUser, networkLeader };

enum { stopService = 1, requestLock, getSettings, getLegends, putSettings, putLegends, releaseLock };

enum { configBytes = sizeof(Configuration), packetBytes = 578 };

/* Version 2 starts with a 40-byte identification and location header.
   The model and journal state are followed on disk by the message buffer. */
typedef struct {
    OSType signature;
    short version;
    Str31 name;
    short landmark;
    Model model;
    JournalState journal;
} SavedJourney;

/* The saved session names each leader by its original slot. Slots
   that cannot be selected are marked 255. */
typedef struct {
    short route;
    unsigned char sender, count, phase, reserved;
    unsigned char status[maxPlayers];
    short routes[maxPlayers];
    Str15 gameName;
    Str15 leaders[maxPlayers];
} RestoredSession;

typedef struct {
    unsigned short year;
    unsigned char month, day;
    TradeNotice notice;
} DatedTrade;

/* Each List Manager cell contains a long score followed by the
   name characters without their Pascal length byte. */
typedef struct {
    long score;
    unsigned char name[256];
} LegendCellData;

/* LDEF 1 has a replaceable procedure address following its first
   word. Keep the resource while the list is using that procedure. */
typedef struct {
    short entry;
    ProcPtr draw;
} ListDefinition;

enum {
    /* The last four bytes of the MECC 4 record identify its format. */
    kEditionOne = 'OTC\314',
    kEditionTwo = 'OTC\206',
    kEditionThree = 'OTC\360'
};

/* The Mac image sets use the eleven column numbers from the Windows
   hunting tables. These names come from the Windows declarations.
   Only the Mac draws chicken. Its six frames occur at all three
   scales in the monochrome, Imag and Ima4 color resources. */
enum { buffalo, deer, rabbit, squirrel, elk, bear, pronghorn, goose, chicken, mallard, tumbleweed, animalTypes };

/* The right and left animation sets each have three scales.
   Smaller ground animals move in the distance, nearer the horizon. */
typedef struct {
    SpriteFrame *right[3];
    SpriteFrame *left[3];
} AnimalFrames;

typedef struct {
    short enterLeft, enterRight, count;
    Rect obstacle[1];
} HuntScene;

enum { firstAnimalKind = -11 };

/* The first row tracks common scenery. Each following row belongs to
   one species, with three sizes in each of the two directions. */
typedef struct {
    ImageListHandle right[3];
    ImageListHandle left[3];
} AnimalSheets;

enum { avoidPurge = 1, allowTemp = 2, preferTemp = 4, queryOnly = 8, clearAllocation = 16, lockAllocation = 32, moveAllocation = 64, purgeableAllocation = 128 };

typedef struct {
    Rect bounds;
    short value, visible, maximum, minimum, procedure;
    long iconID;
    Str255 text;
} ButtonTemplate, **ButtonTemplateHandle;

/* A queued completion message changes userInfo to 2 in FinishCommand. */
enum { effectLimit = 8, resourceEffect = 0, fileEffect = 1 };

/* Each record selects a sample and supplies its pitch and duration.
   A pitch of zero means silence. The last record uses 255 instead. */
typedef struct {
    unsigned char pitch;
    unsigned char sample;
    short duration;
} EffectStep;

typedef union {
    struct {
        Str15 firstFour[4];
        unsigned char to[6], empty[2];
        Str31 lastLine;
    } talk;
    Str15 names[5];
} WagonText;

typedef struct {
    short firstLine, lastPage;
} JournalPage;

typedef struct {
    unsigned short count[8];
} SupplyLimits;

typedef struct {
    short count;
    short index[18];
} ColorSlots;

#endif
