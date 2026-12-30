/* Trail and simulation state shared by the diskette game and demo.
   These declarations supply the storage referred to by the individual
   game segments. See startup_data.h for the application settings. */
#include "application.h"

/* Image fields and palette lookup. The mask selects one to seven bits. */
short fieldMask[8] = { 0, 1, 3, 7, 15, 31, 63, 127 };
short bytesPerGroup[8] = { 0, 1, 1, 3, 1, 5, 3, 7 };
short fieldsPerGroup[8] = { 0, 8, 4, 8, 2, 8, 4, 8 };
short fieldByte[8][8] = {
    { 0 },
    { 0 },
    { 0 },
    { 0, 0, 0, 1, 1, 1, 2, 2 },
    { 0 },
    { 0, 0, 1, 1, 2, 3, 3, 4 },
    { 0, 0, 1, 2 },
    { 0, 0, 1, 2, 3, 4, 5, 6 }
};
short fieldShift[8][8] = {
    { 0 },
    { 0, 1, 2, 3, 4, 5, 6, 7 },
    { 0, 2, 4, 6 },
    { 0, 3, 6, 1, 4, 7, 2, 5 },
    { 0, 4 },
    { 0, 5, 2, 7, 4, 1, 6, 3 },
    { 0, 6, 4, 2 },
    { 0, 7, 6, 5, 4, 3, 2, 1 }
};
unsigned char paletteCount;
unsigned char paletteIndex[256];
unsigned char *paletteRows[350];

/* Wagon movement and the next landmark on the trail. */
short trailMiles;
long trailTicks;
long trailFrameCount;
SpriteState *trailLandmark;
ColorSpec trailColors[8];
unsigned char trailPace;
unsigned long nextTrailStep;
Animator trailAnimator;
ImageListHandle trailImages;
SpriteFrame *trailFrames;
long lastTrailTick;
long lastLandmarkX;

/* Trade terms and the item and quantity substitutions in the offer. */
unsigned short wantedItem;
long wantedQuantity;
unsigned short priceItem;
long priceQuantity;
short skipTrade;
short noTrade;
short tradeOpen;
Str255 stockLabel;
unsigned char wantedUnitKey[4] = "\p^1";
unsigned char wantedUnitSpace[6] = "\p ^1";
unsigned char wantedAmountKey[4] = "\p^0";
unsigned char priceUnitKey[4] = "\p^3";
unsigned char priceUnitSpace[6] = "\p ^3";
unsigned char priceAmountKey[4] = "\p^2";
unsigned char stockAmountKey[4] = "\p^0";

/* Wagon messages and conversations. */
unsigned char recipientCount;
unsigned char recipients[maxRecords];
ListHandle talkList;
short talkRows;
short speaker = 1;
Str255 talkPrompt;
Str31 talkLine1;
Str31 talkLine2;
union {
    struct {
        Str15 firstFour[4];
        unsigned char to[6], empty[2];
        Str31 lastLine;
    } talk;
    Str15 names[5];
} wagonText = {
    { { "\p", "\p", "\p", "\p" }, "\p to ", "\p", "\p" }
};

/* Cached health and supplies in the status dialog. */
unsigned short memberConditions[5];
unsigned short statusSupplies[supplyCount];
short statusOccupation;
long statusMoney;
unsigned short statusHealth;
unsigned short statusMembers;
short refreshWagon;
unsigned short statusSlot;
unsigned char supplySpaces[6] = "\p    ";
unsigned char nameDash[4] = "\p \320";
unsigned char statusSerial;
unsigned char statusBlink;
short displayedTemperature;
RGBColor thermometerColor = { 0xff00, 0, 0x0700 };

/* Network lobby and recently seen players. */
LobbyEntry listings[maxListings];
unsigned char lobbyCount;
long lobbyTime;
long playerSeen[maxPlayers];
short journeyIndex;
SndChannelPtr soundChannel;
short soundResource = -1;
Boolean effectSequence;
short effectIndex;
short effectCount;
Handle effectResource;
SignedByte resourceState;
short queuedEffects[effectLimit];

/* River crossing, damage and reports from the other wagons. */
short crossingAnimation;
short crossingResult;
short crossingChoice;
Crossing crossing;
unsigned char crossingCount;
Boolean crossingDamage;
short riverStep;
unsigned long riverTime;
Animator riverAnimator;
ImageListHandle riverImages;
SpriteFrame *riverFrames;
SpriteFrame *riverMasks;
Boolean riverActive;
Rect readyBounds;
Rect waitingBounds;
short readyCount;
short waitingCount;
short previousReady;
short previousWaiting;
unsigned long crossingDeadline;
short crossingRoute;
unsigned char crossingHost;
unsigned long reportInterval;
unsigned long reportRemaining;
Boolean crossingReported;

/* Rafting, collisions and losses on the Columbia. */
Boolean raftDrowned[5];
Boolean paintSky;
Boolean detailedRaft;
Boolean rockActive[maxRocks];
float rockSlope[maxRocks];
float rockDrift[maxRocks];
short raftPause;
short rockLimit;
short probeX = noPreviousLane;
short rockX[maxRocks];
short rockY[maxRocks];
short rockCount;
short rockCooldown;
short raftLeft;
short raftWidth;
short raftDirection;
Crossing raftDamage;
Record raftParty;
Boolean raftReported;
short raftTicks;
Animator raftAnimator;
SpriteFrame *raftFrames;
SpriteFrame *rightBank;
SpriteFrame *leftBank;
SpriteFrame *raftMasks;
unsigned long raftNextTick;
ImageListHandle raftImages;
ImageListHandle rightImages;
ImageListHandle leftImages;
RGBColor raftWater = { 0, 0, 0xff00 };
RGBColor raftSky = { 0x2600, 0xc900, 0xff00 };
RGBColor raftBorder = { 0xff00, 0xf66d, 0x8997 };
RGBColor raftPanel = { 0xff00, 0xf66d, 0x8997 };
unsigned char memberSpace[4] = "\p ";
unsigned char leaderSpace[4] = "\p ";
ImageListHandle controlImages;

/* Network packet handlers, delivery queue and receipt tracking. */
long nextSerial;
short handlerCount;
MessageHandler handlers[12];
unsigned char players;
Ptr sessionValue;
short outboxFull;
Boolean deliveryActive;
Ptr receiveArea;
Packet *outbox;
Ptr sendArea;
short localMode;
MPPParamBlock socketInfo;
Boolean socketOpen;
ModelClock *packetClock;
unsigned char packetInitFifth[10] = "\pPktInit5";
unsigned char packetInitFourth[10] = "\pPktInit4";
unsigned char packetInitFirst[10] = "\pPktInit1";
unsigned char filterRoutine[14] = "\pPktAddFilter";

/* Journey simulation, clock and pending events. */
unsigned char dayTicks;
Boolean receivedParts[8];
long fragmentSerial[8];
Model *incomingGame;
ModelClock *modelClock;
short pendingCount;
PartyEvent *pendingEvents;
short deathNotice;
short crossingActive;
unsigned char crossingDeath;

/* Twelve months per climate zone, beginning in January. */
signed char monthDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
short precipitation[6][12] = {
    {  39,  42,  78, 99, 144, 144, 117, 120, 126, 90,  57,  45 },
    {  15,  15,  30, 63,  90,  99,  81,  66,  48, 30,  15,  15 },
    {  15,  15,  27, 48,  63,  39,  30,  18,  27, 27,  21,  15 },
    {  15,  21,  36, 69,  75,  39,  24,  15,  33, 42,  24,  18 },
    {  45,  39,  39, 36,  36,  27,   9,   9,  18, 30,  39,  42 },
    { 171, 123, 108, 69,  63,  48,  15,  30,  51, 99, 162, 192 }
};
signed char temperatures[6][12] = {
    { 19, 23, 33, 46, 55, 65, 70, 68, 60, 49, 35, 24 },
    { 13, 18, 26, 39, 49, 59, 65, 63, 53, 41, 27, 17 },
    { 13, 17, 22, 32, 42, 52, 61, 59, 48, 37, 23, 16 },
    { 10, 14, 22, 33, 42, 51, 59, 57, 47, 36, 21, 11 },
    { 20, 26, 32, 40, 48, 55, 64, 62, 53, 42, 30, 22 },
    { 28, 33, 36, 41, 47, 51, 56, 56, 53, 44, 36, 31 }
};

/* Names retained by the game for allocation failures. */
unsigned char modelInitSecond[12] = "\pModelInit2";
unsigned char modelInitFirst[12] = "\pModelInit1";
unsigned char modelInitThird[12] = "\pModelInit3";
unsigned char modelInitFourth[12] = "\pModelInit4";
unsigned char emptyParameter[2] = "\p";
unsigned char releaseRoutine[12] = "\pModelIdle";
unsigned char readRoutine[12] = "\pModelIdle";
