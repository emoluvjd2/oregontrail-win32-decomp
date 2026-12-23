/* State shared by the wagon panels, sound, travel and network code.
   Journal queues live with the journal. The startup and registration
   code owns the settings restored when a saved game opens. */
#include "application.h"

/* Wagon status. The travel dialogs keep the four displayed names here. */
Str15 statusNames[4];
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

/* Thermometer panel. */
short displayedTemperature;
RGBColor thermometerColor = {0xff00, 0, 0x0700};

/* Players and games visible in the AppleTalk lobby. */
LobbyEntry listings[maxListings];
unsigned char lobbyCount;
long lobbyTime;
long playerSeen[maxPlayers];
short journeyIndex;

/* System sound channel and queued effects. */
SndChannelPtr soundChannel;
short soundResource = -1;
Boolean effectSequence;
short effectIndex;
short effectCount;
Handle effectResource;
SignedByte resourceState;
short queuedEffects[effectLimit];

/* River crossing and waiting for the other wagons. */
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
unsigned char crossingHost;
unsigned long crossingDeadline;
unsigned long reportInterval;
unsigned long reportRemaining;
Boolean crossingReported;

/* Columbia River rafting. The three moving rocks have separate positions
   and drift rates. */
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

/* The party enters the raft with a separate copy of the wagon and its supplies. */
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
RGBColor raftWater = {0, 0, 0xff00};
RGBColor raftSky = {0x2600, 0xc900, 0xff00};
RGBColor raftBorder = {0xff00, 0xf66d, 0x8997};
RGBColor raftPanel = {0xff00, 0xf66d, 0x8997};

/* Spaces used when joining names in messages. */
unsigned char memberSpace[4] = "\p ";
unsigned char leaderSpace[4] = "\p ";
ImageListHandle controlImages;

/* AppleTalk packet delivery. Each outgoing packet tracks the remaining
   retries and acknowledgments from individual players. */
long nextSerial;
short handlerCount;
MessageHandler handlers[12];
unsigned char players;
Ptr sessionValue;
short outboxFull;
Ptr receiveArea;
Packet *outbox;
Ptr sendArea;
short network;
MPPParamBlock socketInfo;
Boolean socketOpen;
ModelClock *packetClock;
unsigned char packetInitFifth[10] = "\pPktInit5";
unsigned char packetInitFourth[10] = "\pPktInit4";
unsigned char packetInitFirst[10] = "\pPktInit1";
unsigned char filterRoutine[14] = "\pPktAddFilter";

/* Simulation clock, changes awaiting service and incoming model fragments. */
unsigned long lastModelTime;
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

/* Calendar and monthly climate tables. Each row of a climate table represents one weather zone. */
signed char monthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
short precipitation[6][12] = {
    { 39,  42,  78,  99, 144, 144, 117, 120, 126,  90,  57,  45},
    { 15,  15,  30,  63,  90,  99,  81,  66,  48,  30,  15,  15},
    { 15,  15,  27,  48,  63,  39,  30,  18,  27,  27,  21,  15},
    { 15,  21,  36,  69,  75,  39,  24,  15,  33,  42,  24,  18},
    { 45,  39,  39,  36,  36,  27,   9,   9,  18,  30,  39,  42},
    {171, 123, 108,  69,  63,  48,  15,  30,  51,  99, 162, 192}
};
signed char temperatures[6][12] = {
    { 19,  23,  33,  46,  55,  65,  70,  68,  60,  49,  35,  24},
    { 13,  18,  26,  39,  49,  59,  65,  63,  53,  41,  27,  17},
    { 13,  17,  22,  32,  42,  52,  61,  59,  48,  37,  23,  16},
    { 10,  14,  22,  33,  42,  51,  59,  57,  47,  36,  21,  11},
    { 20,  26,  32,  40,  48,  55,  64,  62,  53,  42,  30,  22},
    { 28,  33,  36,  41,  47,  51,  56,  56,  53,  44,  36,  31}
};
unsigned char modelInitSecond[12] = "\pModelInit2";
unsigned char modelInitFirst[12] = "\pModelInit1";
unsigned char modelInitThird[12] = "\pModelInit3";
unsigned char modelInitFourth[12] = "\pModelInit4";
