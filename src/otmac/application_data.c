/* Macintosh CD game data. Group the variables used by each subsystem
   together. MPW C emits the data in reverse declaration order and Link
   places it below A5. Names and group boundaries are inferred from
   the code that reads and writes each field. */
#include "application.h"

/* Image decompression and palette lookup. */

/* The sample width selects the row, with row zero unused. At three
   bits per sample, for example, eight values fill three bytes. */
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

/* Trail animation. */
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

/* Trading and display of the offer. */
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

/* Conversation and wagon messages. */
unsigned char healthyText[12] = CD_MESSAGE(healthyText);
unsigned char recipientCount;

/* A dialog with a list of wagons selects recipients by slot, then
   passes the chosen names to a separate message dialog. */
unsigned char recipients[maxRecords];
ListHandle talkList;
short talkRows;
short speaker = 1;

/* TalkOptions copies a Pascal resource string here. The prompt has
   room for a full Str255 before speaker. The name fields have only
   32 bytes each. These capacities follow the adjacent A5 addresses. */
Str255 talkPrompt;
Str31 talkLine1;
Str31 talkLine2;

/* Wagon status. */

/* These are two views of the same CD addresses. The fifth status
   name begins at the " to " string. Its bytes can also reach the
   empty string and part of the last dialog parameter. */
WagonText wagonText = {
    { { "\p", "\p", "\p", "\p" }, "\p to ", "\p", "\p" }
};
unsigned short memberConditions[5];
unsigned short statusSupplies[8];
short statusOccupation;
long statusMoney;
unsigned short statusHealth;
unsigned short statusMembers;
short refreshWagon;

/* Cached values for the selected wagon in the status dialog. */
unsigned short statusSlot;
unsigned char supplySpaces[6] = "\p    ";
unsigned char nameDash[4] = "\p \320";
Boolean refreshingScene;
unsigned char statusSerial;
unsigned char statusBlink;

/* Weather and temperature. */
short displayedWeather;

/* The thermometer has five equal steps. The timer repaints only
   when the saved model's temperature changes. */
short displayedTemperature;
RGBColor thermometerColor = { 0xff00, 0, 0x0700 };

/* Network lobby. */
LobbyEntry listings[60];
unsigned char lobbyCount;
long lobbyTime;
long playerSeen[maxPlayers];
short journeyIndex;

/* Sound effects and playback queue. */
Boolean soundManager3;
SndChannelPtr soundChannel;
short soundResource = -1;
Boolean effectSequence;

/* Main uses this signed index for four-byte records. It advances
   independently of the number of effects waiting in the queue. */
short effectIndex;
short effectCount;
Handle effectResource;
SignedByte resourceState;
short effectKind;
short queuedEffects[effectLimit];
short queuedKinds[effectLimit];
Ptr soundBuffer;

/* River crossings. */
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

/* The river action owns two sets of 20 frame descriptors. Only
   frames 7, 9 and 12 need masks. The scene uses separate scripts
   for the intact and damaged wagon. */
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
unsigned char feetText[6] = "\pfeet";
unsigned char footText[6] = "\pfoot";

/* Rafting on the Columbia. */
Boolean raftDrowned[5];
Boolean paintSky;
Boolean detailedRaft;
Boolean rockActive[3];
float rockSlope[3];
float rockDrift[3];
short raftPause;
short rockLimit;
short probeX = -999;
short rockX[3];
short rockY[3];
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

/* Party names and control images. */
unsigned char memberSpace[4] = "\p ";
unsigned char leaderSpace[4] = "\p ";
ImageListHandle controlImages;

/* Network packets and retransmission. */
long nextSerial;
short handlerCount;
MessageHandler handlers[12];
unsigned char players;

/* EndSession and ModelIdle both clear this four-byte value.
   No surviving reference identifies its nonzero meaning. */
long sessionValue;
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

/* The original name survives in the error parameter. */
unsigned char filterRoutine[14] = "\pPktAddFilter";

/* Journey simulation and random events. */
unsigned char dayTicks;
unsigned char receivedParts[8];
long fragmentSerial[8];
Model *incomingGame;
ModelClock *modelClock;
short pendingCount;
PartyEvent *pendingEvents;
short deathNotice;
short crossingActive;
Boolean picturesActive;
EventChoice currentEvent;
EventChoice chosenEvent;
short badWaterLandmark;
short waterLandmark;
short grassLandmark;
short fruitLandmark;
unsigned char crossingDeath;

/* Calendar and climate by zone. */
signed char monthDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
short precipitation[6][12] = {
    {  39,  42,  78, 99, 144, 144, 117, 120, 126, 90,  57,  45 },
    {  15,  15,  30, 63,  90,  99,  81,  66,  48, 30,  15,  15 },
    {  15,  15,  27, 48,  63,  39,  30,  18,  27, 27,  21,  15 },
    {  15,  21,  36, 69,  75,  39,  24,  15,  33, 42,  24,  18 },
    {  45,  39,  39, 36,  36,  27,   9,   9,  18, 30,  39,  42 },
    { 171, 123, 108, 69,  63,  48,  15,  30,  51, 99, 162, 192 }
};

/* Each weather zone has twelve monthly values, January first.
   Precipitation is a threshold on a roll from 0 through 999. */
signed char temperatures[6][12] = {
    { 19, 23, 33, 46, 55, 65, 70, 68, 60, 49, 35, 24 },
    { 13, 18, 26, 39, 49, 59, 65, 63, 53, 41, 27, 17 },
    { 13, 17, 22, 32, 42, 52, 61, 59, 48, 37, 23, 16 },
    { 10, 14, 22, 33, 42, 51, 59, 57, 47, 36, 21, 11 },
    { 20, 26, 32, 40, 48, 55, 64, 62, 53, 42, 30, 22 },
    { 28, 33, 36, 41, 47, 51, 56, 56, 53, 44, 36, 31 }
};
unsigned char modelInitSecond[12] = "\pModelInit2";
unsigned char modelInitFirst[12] = "\pModelInit1";
unsigned char modelInitThird[12] = "\pModelInit3";
unsigned char modelInitFourth[12] = "\pModelInit4";

/* Message queues. */
unsigned char emptyParameter[2] = "\p";
unsigned char releaseRoutine[12] = "\pModelIdle";
unsigned char readRoutine[12] = "\pModelIdle";
JournalQueue firstQueue;
JournalQueue secondQueue;

/* Journal pages and scrolling. */
JournalQueue *activeJournal;
JournalState journalState;
unsigned char *journalData;
short *lineOffsets;
short *recordOffsets;
ControlHandle journalBar;
JournalPage journalPage;
unsigned long scrollTick;
short pendingIndex;
unsigned char *pendingHeading;
short visibleCount;
Message *visibleEntries;
ItemHandle journalItem;
short lineHeight;
FontInfo journalFont;
ItemHandle journalPanel;
short openedJournal;

/* Message substitutions. */

/* The CD retains a separate Pascal string for each use of ^0.
   An event names a member of this party directly. For other parties
   it identifies someone in the named wagon. */
unsigned char otherKey[4] = "\p^6";
unsigned char localKey[4] = "\p^6";
unsigned char personKey[4] = "\p^0";
unsigned char wagonKey[4] = "\p^0";
unsigned char companionKey[4] = "\p^0";
unsigned char leaderKey[4] = "\p^0";
unsigned char governmentKey[4] = "\p^5";
unsigned char captainKey[4] = "\p^6";
unsigned char speedKey[4] = "\p^5";
unsigned char durationKey[4] = "\p^5";
unsigned char crossingKey[4] = "\p^5";
unsigned char trainKey[4] = "\p^0";
unsigned char weightKey[4] = "\p^5";
unsigned char paymentKey[4] = "\p^4";
unsigned char requestedKey[4] = "\p^2";
unsigned char secondKey[4] = "\p^3";
unsigned char firstKey[4] = "\p^0";
unsigned char emptyTradeLabel[2] = "\p";
unsigned char noteKey[4] = "\p^1";
unsigned char numberKey[4] = "\p^5";
unsigned char recipientKey[4] = "\p^5";
unsigned char itemsKey[4] = "\p^2";
unsigned char ruleKey[4] = "\p^5";
unsigned char leaveKey[4] = "\p^6";
unsigned char groupKey[4] = "\p^5";
unsigned char paceKey[4] = "\p^5";
unsigned char daysKey[4] = "\p^5";
unsigned char dateEnd[4] = "\p \245";
unsigned char dateComma[4] = "\p, ";
unsigned char dateBullet[4] = "\p\245 ";
unsigned char vanishedKey[4] = "\p^6";
unsigned char startingCountKey[4] = "\p^5";
unsigned char startKey[4] = "\p^6";
unsigned char resumedCountKey[4] = "\p^5";
unsigned char resumeKey[4] = "\p^6";
unsigned char stopKey[4] = "\p^5";
unsigned char rationKey[4] = "\p^5";
unsigned char partKey[4] = "\p^2";
unsigned char ownerKey[4] = "\p^6";
unsigned char possessiveEnding[4] = "\p\325s";
unsigned char yourWagon[6] = "\pyour";
unsigned char pluralKey[4] = "\p^5";
unsigned char oneEnding[4] = "\p ";
unsigned char membersEnding[4] = "\ps ";
unsigned char lossCountKey[4] = "\p^7";

/* Queue and journal errors. */

/* All six error parameters preserve the original function name.
   The CD keeps a separate Pascal string for each allocation. */
unsigned char nextRoutine[10] = "\pNextMsg";
unsigned char cacheError[18] = "\pInitMessagePanel";
unsigned char lineError[18] = "\pInitMessagePanel";
unsigned char offsetError[18] = "\pInitMessagePanel";
unsigned char dataError[18] = "\pInitMessagePanel";
unsigned char secondQueueError[18] = "\pInitMessagePanel";
unsigned char firstQueueError[18] = "\pInitMessagePanel";

/* Application startup and memory checks. */
Handle memoryReserve;
unsigned char diskWriteError[12] = "\pDiskError";
unsigned char diskReadError[12] = "\pDiskError";
unsigned char startupThird[14] = "\pMECCStartUp3";
unsigned char memorySizeError[10] = "\pMemSize";
unsigned char heapSizeError[10] = "\pHeapSize";
unsigned char startupSecond[14] = "\pMECCStartUp2";
unsigned char startupFirst[14] = "\pMECCStartUp1";

/* Trail map and travel controls. */
short arrivedLandmark = -1;
MapPath mapPaths[8];
unsigned long sceneSoundTime;
short displayedRations;
short mapMiles;
short displayedPace;
unsigned char emptyArticle[2];

/* The trail caption removes the leading article from river names. */
unsigned char articleText[6] = "\pthe ";

/* Game options and passwords. */
Boolean managementEnabled;
Handle activeListDefinition;
TEHandle passwordEdit;
short passwordField;
Point timeClick;
short huntTimeChoice;
short updateTimeOnly;
Rect speedBox = { 37, 41, 111, 173 };

/* STR# 2048 contains the title followed by the six hunt lengths.
   This dialog stores the one-based menu item in the model options. */
Rect huntTimeBox = { 130, 8, 150, 194 };
Rect timeMenuBox;
short legendNameWidth;

/* Dialog and menu errors. */
char networkAlertError[] = "NetworkAlert";
unsigned char passwordInstallError[12] = "\pPWInstall";
unsigned char installListError[14] = "\pInstallList";
unsigned char listInstallError[14] = "\pLInstallList";
unsigned char highScoreCloseError[12] = "\pHSDialog()";
unsigned char highScoreOpenError[12] = "\pHSDialog()";

/* The hint is a Pascal string. The configuration record reserves
   twelve bytes for the password, with a ten-character limit. */
unsigned char emptyHint[2];
unsigned char editReleaseError[28] = CD_MESSAGE(editReleaseError);
unsigned char editGetError[24] = CD_MESSAGE(editGetError);

/* Application events. */
short quitting;
short appleEventsAvailable;
GrafPtr priorTrailPort;
Boolean raftPaused;
RgnHandle mouseRegion;
unsigned long nextEventCheck;
unsigned char dataFilesMissing[30] = CD_MESSAGE(dataFilesMissing);
unsigned char getWindowError[14] = "\pGetNewWindow";
unsigned char allocateWindowError[16] = "\pAllocateWindow";
unsigned char initError[8] = "\pInit1";
unsigned char newMenuBarError[12] = "\pGetNewMBar";

/* Bitmap colors, reflection and depth conversion. */
Boolean swapColors;
Boolean reflectImage;
unsigned char replaceTwo;
unsigned char replaceOne;
unsigned char reverseBits[256];
ImageRecord *paletteSource;

/* Display converts pairs of indexed pixels to a packed four-bit image.
 * The first lookup supplies the high nibble, the second the low nibble. */
unsigned char paletteToNibble[256] = { CD_PALETTE(paletteToNibble) };
unsigned char convertError[14] = "\pPMap256To16";
unsigned char imageError[14] = "\pImagToBitMap";

/* Hunt conditions and shooting. */
short huntSeconds[6] = { 20, 30, 45, 60, 90, 120 };

/* The processor check restricts the artwork to one scale. The
   original sprites still move horizontally on this path. */
Boolean singleHuntScale = 1;

/* The indices here follow the Mac image sets, which have eleven
   slots. The last is absent from the ordinary seasonal draws. */
short animalChance[animalTypes];
Boolean huntMasked[12][20];
Boolean huntLoaded[12];
Boolean hunting;
Boolean repaintHunt;
Boolean huntGrass;
Boolean huntWinter;
Boolean huntWater;
Boolean huntWest;
Boolean huntWeatherFlag;
Boolean animalsAlerted;
ImageListHandle huntScenery;
ImageListHandle huntBackground;
short sceneryY;
short sceneryX;
short huntRegion;
short animalCount;
short huntHits;
short huntChanceTotal;
short foodBroughtBack;
short bulletsUsed;

/* On the return from the hunt, distinguish the carrying limit from
   the amount of space still available in the wagon. */
short foodShot;
short huntSnow;

/* Hunt scenery and timing. */
short huntScene;
RGBColor huntSky;
RGBColor huntGround;
short lastHuntMile;
short huntCarryLimit;
short huntVariant;
HuntScene **huntLimits;
short huntPicture;
RGBColor huntYellow = { 0xff00, 0xf66d, 0x8997 };
RGBColor huntGreen = { 0, 0xc900, 0x1b00 };
RGBColor huntWhite = { 0xffff, 0xffff, 0xffff };
RGBColor huntBlue = { 0x2600, 0xc900, 0xff00 };
RGBColor huntGray = { 0xb0a4, 0xb0a4, 0xb0a4 };
short huntDuration;
long huntEnd;

/* Animal and scenery animation. */
Animator huntAnimator;
SpriteFrame *huntFrames;
SpriteFrame *sceneryMasks;
AnimalFrames animalImages[animalTypes];
AnimalFrames animalMasks[animalTypes];
Boolean markerActive;
short markerTicks;
Boolean changeHuntScene;
short huntAttemptLimit;
short huntAttempts;
short huntPounds;

/* Movement, weight and grazing by species. */

/* Stored as the last frame index. OpenImages expects the count. */
short animalFrameCount[animalTypes] = { 8, 8, 4, 4, 8, 9, 7, 11, 5, 11, 5 };
short animalStartFrames[animalTypes] = { 3, 4, 0, 0, 4, 0, 3, 0, 0, 0, 0 };
short animalEndFrames[animalTypes] = { 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 0 };
short animalStep[animalTypes] = { 3, 8, 9, 7, 6, 4, 10, 8, 8, 8, 5 };
short animalDelay[animalTypes] = { 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2 };
short minimumWeight[animalTypes] = { 250, 35, 1, 1, 175, 90, 20, 2, 1, 1, 0 };
short weightVariation[animalTypes] = { 270, 25, 2, 1, 180, 30, 10, 3, 1, 1, 0 };
unsigned long alertEnd;
CursHandle huntCursor;
long huntNext;
AnimalSheets animalSheets[animalTypes];
unsigned long grazeEnd;
unsigned long animalTick;
unsigned long grazeStart;

/* Hunt results. */
unsigned char huntReturnKey[4] = "\p^0";
unsigned char huntUnitKey[4] = "\p^2";
unsigned char huntAmountKey[4] = "\p^1";
unsigned char huntPartyKey[4] = "\p^0";
unsigned char huntFirstValueKey[4] = "\p^1";
unsigned char huntFirstNameKey[4] = "\p^0";

/* Scores and legends. */
short scoreCategory;
ScoreList legends;

/* System and session settings. */
GrafPtr trailPort;

/* SysEnvirons fills this record. Later systems refine its fields with Gestalt. */
SysEnvRec systemInfo;
Boolean colorResources;
long powerManager;
long cpuIdle;
long serialPower;
short demonstration;

/* The death display waits for the effect to finish. With effects
   disabled it uses two consecutive timer intervals instead. */
Boolean effectsEnabled = true;
Boolean openSavedJourney;
Boolean configCreated;
short registrationState;

/* Current, displayed and saved journeys. */
Model *game;
Model *displayGame;
long modelUpdates;
Model *savedGame;
LobbyMessage lobby;

/* The store increments this on entry and decrements it on exit. */
short activityDepth;
short sessionState;
short previousLandmark = -2;
unsigned char localSlot;
unsigned char sender;
short senderRoute;

/* Route, distances, prices and inventory. */
short trailSceneFrames[trailStopCount] = { 0, 13, 13, 1, 2, 3, 4, 5, 6, 13, 7, 8, 13, 9, 10, 11, 12, 14 };

/* The first leg leads to the Kansas River. Zero denotes no alternate. */
LegLength legMiles[trailStopCount] = {
    { 102,   0 },
    {  83,   0 },
    { 119,   0 },
    { 250,   0 },
    {  86,   0 },
    { 190,   0 },
    { 102,   0 },
    {  57, 125 },
    { 162,   0 },
    { 144,   0 },
    {  57,   0 },
    { 182,   0 },
    { 114,   0 },
    { 160,   0 },
    {  55, 125 },
    { 120,   0 },
    { 100,   0 }
};
LegLength mapSteps[trailStopCount] = {
    {  4,  0 },
    { 12,  0 },
    {  7,  0 },
    { 22,  0 },
    {  6,  0 },
    { 15,  0 },
    {  6,  0 },
    {  8,  3 },
    {  4,  0 },
    {  7,  8 },
    {  4,  0 },
    { 14,  0 },
    {  8,  0 },
    { 11,  0 },
    {  8, 12 },
    {  7,  0 },
    { 10,  7 }
};
long startingCash[8] = { 160000, 80000, 80000, 120000, 40000, 120000, 80000, 40000 };

/* Cents per selling unit. The first percentage applies to the
   starting location, before the first landmark is reached. */
/* Fresh food has no selling price. SetupTrade reads this eighth entry. */
unsigned short basePrices[8] = { 2000, 1000, 200, 1000, 1000, 1000, 20 };
unsigned char storePercent[] = { 100, 100, 100, 125, 125, 150, 150, 150, 175, 175, 175, 200, 200, 225, 250, 250, 250, 250 };
SupplyLimits supplyLimits = {
    { 40, 50, 1980, 3, 3, 3, 2000, 1000 }
};
short talkSlots[maxRecords];

/* Player preferences and text styles. */
short configMode;
ConfigSettings settings;
ItemStyle welcomeStyle = { 6322, bold, srcOr, 14, 0 };
ItemStyle lossStyle = { 6322, normal, srcOr, 12, 0 };
ItemStyle helpStyle = { 6322, bold, srcOr, 12, 0 };

/* File and picture operations. */
Boolean guardHeap;
unsigned char pictureRoutine[10] = "\pPictProc";
signed char transferStatus = -3;

/* Resume a saved journey. */
RestoredSession *restore;
short resumeSingle;
short resumedJournal;
Ptr restoreGame;
Ptr restoreNames;
TEHandle modelText;
Ptr restoreData;

/* Journal export. */
short exportFile = -1;
short exportVolume;
ListHandle restoreList;
short restoreRow;
unsigned char restoreSlots[maxPlayers];
unsigned char restorePhase;
short restoreCount;

/* MPW translates the newline escape to a carriage return. */
unsigned char lineBreak[4] = "\p\n";

/* The Export error handler uses this name only if the close fails. */
unsigned char closeRoutine[12] = "\pCloseFile";
unsigned char logName[12] = CD_MESSAGE(logName);
unsigned char exportPrompt[16] = CD_MESSAGE(exportPrompt);
unsigned char exportResourceError[16] = "\pSaveGameGetRes";

/* Final score and ending pictures. */

/* STR# 3005 lists the eight occupations in this order. Store twice
   the bonus so that half points can be rounded up using integers. */
short occupationBonus[8] = { 2, 4, 4, 2, 6, 3, 5, 7 };
long endingScore;
unsigned long pictureEndTick;
short deathDelay;
short deathSilent;
Boolean pictureFlag;
Boolean alternateSound;
long pictureBase;
long alternateBase;
short pictureSelection;
short secondPicture;
long pictureSound;
Point pictureClick;
short firstLeader;

/* Score substitutions. */

/* STR# 3004 uses one substitution for health and one for each
   point value. Each occurrence below owns a distinct Pascal string. */
unsigned char healthNoteKey[4] = "\p^0";
unsigned char halfBonus[4] = "\p.5";
unsigned char moneyPointsKey[4] = "\p^1";
unsigned char freshPointsKey[4] = "\p^1";
unsigned char foodPointsKey[4] = "\p^1";
unsigned char bulletPointsKey[4] = "\p^1";
unsigned char clothingPointsKey[4] = "\p^1";
unsigned char partPointsKey[4] = "\p^1";
unsigned char oxenPointsKey[4] = "\p^1";
unsigned char wagonPointsKey[4] = "\p^1";
unsigned char oneWagon[4] = "\p1";
unsigned char survivorPointsKey[4] = "\p^1";
unsigned char healthKey[4] = "\p^0";

/* Display devices and QuickDraw. */
Boolean preferColor;
Boolean hasColorQD;

/* Detect the newer palette services before allocating the second image
   buffer. A color-capable System 6 machine can still lack these traps. */
Boolean hasPaletteExtensions;
Boolean colorDisplay;
GDHandle displayDevice;
short displayDepth = 1;
RGBColor panelOrange = { 0xf500, 0x9600, 0x1a00 };
RGBColor displayColor = { 0xff00, 0xf66d, 0x8997 };

/* Dialog editing and saved bindings. */

/* Keep one level of saved dialog bindings. The shorter digit limit
   for an edit field can change without disturbing the other fields. */
TEHandle activeEdit;
ItemHandle editingItem;
short limitEditWidth;
short editWidth;
short activeDigits;
short activeFields;
short activeAccept;
short activeCancel;
short activeRestrictEntry;
ItemHandle activeDialog;
short activeButton;
short savedAccept;
short savedCancel;
short savedFields;
short savedRestrictEntry;
short savedDigits;
ItemHandle savedDialog;
short savedButton;

/* Image buffers and window actions. */

/* The two strip buffers are shared with UnPack. Monochrome
   reflection uses the first buffer alone. */
Handle imageBuffer;
Handle secondBuffer;
ItemHandle displayRoot;
short actionCount;
ItemAction actionQueue[maxActions];
unsigned long lastTick;
short timerCount;
ItemTimer timers[maxTimers];

/* The first open event attaches the root window. Further opens add
   a panel unless its action is already on the list. */
ImageListHandle frameImages;

/* Display uses the selected index times eight to copy a QuickDraw Rect.
 * Fields are top, left, bottom and right. Index zero is the empty panel. */
Rect displayPanels[14] = {
    {   0,   0,   0,   0 },
    {   9,   9, 313,  61 },
    {   9,  64,  86, 326 },
    {  89,  64, 208, 326 },
    {   9,  64, 164, 326 },
    { 167,  64, 208, 326 },
    { 211,  64, 313, 326 },
    {   9, 329, 260, 448 },
    { 263, 329, 313, 448 },
    {   9, 451, 313, 503 },
    {   9,  64, 208, 326 },
    { 165,  64, 313, 326 },
    {   9,  64, 313, 326 },
    {   9,   9, 313, 503 }
};
ItemHandle trackedItem;
short trackedPart;

/* Display error messages. */
unsigned char emptyParam3[2] = "\p";
unsigned char emptyParam2[2] = "\p";
unsigned char emptyParam1[2] = "\p";
unsigned char emptyParam0[2] = "\p";

/* Game documents. */
SavedJourney *savedJourney;
short gameFile = -1;
FSSpec journeyFile;
FSSpec configPath;
OSType documentType;
unsigned char confirmSavePrompt[24] = CD_MESSAGE(confirmSavePrompt);
unsigned char savePrompt[24] = CD_MESSAGE(savePrompt);
unsigned char putFileError[16] = "\pDisplayPutFile";
unsigned char openPrompt[2];
unsigned char getFileError[16] = "\pDisplayGetFile";
unsigned char gameCloseError[16] = "\pGameCloseFile";
unsigned char wrongVersionMessage[56] = CD_MESSAGE(wrongVersionMessage);
unsigned char loadAllocationError[16] = "\pLoadGameAlloc";
unsigned char savedGameName[12] = CD_MESSAGE(savedGameName);
unsigned char saveAllocationError[16] = "\pSaveGameAlloc";

/* Configuration file and network registration. */
Configuration *config;
short configFile = -1;
unsigned long configModified;
Boolean configEnabled = 1;
unsigned char networkObject[33] = "\p=";
unsigned char networkZone[33] = "\p*";
ATPParamBlock configResponse;
MPPParamBlock configName;
ATPParamBlock configRequest;
long configA5;
Ptr configPacket;
Ptr registeredName;
EntityName *serviceName;
Boolean serviceKnown;
AddrBlock serviceAddress;
BDSElement configReply;
Boolean configLocked;
unsigned long configLockTick;
Boolean configPending;
unsigned long configTick;
Boolean demoConfigReady;

/* Configuration errors. */
unsigned char configOpenMasterError[12] = "\pOpenMaster";
unsigned char configDelayError[14] = "\pMasterDelay";
unsigned char configCreateError[14] = "\pConfCreate1";

/* The configuration file and the journal export have separate
   names for reporting failures when closing a file. */
unsigned char configCloseError[16] = "\pConfCloseFile";
unsigned char configInitThird[12] = "\pConfInit3";
unsigned char configInitSecond[12] = "\pConfInit2";
unsigned char configInitFirst[12] = "\pConfInit1";

/* Alerts and modal dialogs. */
unsigned char reopenModalError[18] = "\pOpenModalDialog";
unsigned char emptyTrimmed[2] = "\p";
unsigned char openModalError[18] = "\pOpenModalDialog";
unsigned char getAlertError[10] = "\pGetAlert";
unsigned char centeredAlertError[16] = "\pDCenteredAlert";

/* Store purchases. */
short order[7];
unsigned char orderItem;
short orderAmount;
short storeMode;
unsigned char noMore[2] = "\p";

/* Page controls. */
short pageNumber = 1;
short selectedPage;
Boolean pageSound;
unsigned char pageTotalSuffix[8] = CD_MESSAGE(pageTotalSuffix);
unsigned char pageNumberSpace[4] = "\p  ";

/* Animation graphics state. */
CGrafPtr savedWorld;
GDHandle savedScreen;
RGBColor surfaceColor = { 0xff00, 0xf66d, 0x8997 };
unsigned char commandError[10] = "\pScriptor";

/* Both error sites carry a separate copy of this routine's name. */
unsigned char scriptError[10] = "\pScriptor";

/* Title animation and credits. */
Animator titleAnimator;
SpriteFrame *titleFrames;

/* The CD saves these two values on creation. Neither has a known reader. */
unsigned long titleTime;
Boolean titleFlag;
ColorSlots colorSlots;
CTabHandle pictureColors;
long slowColorTick;
long fastColorTick;
ImageListHandle titleImages;

/* The title and the list of legends are two dialogs that hand control
   to each other on a timer. Both have an empty substitution string. */
unsigned char titleParameter[2] = "\p";
unsigned char legendParameter[2] = "\p";
Boolean alternateCredits;

/* About panel and scrolling credits. */
DialogPtr startupDialog;
GrafPtr startupPort;

/* About panel and the single-pixel strips used to scroll the credits. */
Rect creditArea;
short showSystemInfo;
short applicationFile;
short applicationVolume;
short applicationLocked;
short diskLocked;
Str255 applicationName;
OffscreenPort creditSurface;
Rect creditSource;
Rect creditDestination;
short creditHeight;
long creditTick;
unsigned char setupDialogReleaseError[32] = CD_MESSAGE(setupDialogReleaseError);
unsigned char setupDialogGetError[28] = CD_MESSAGE(setupDialogGetError);