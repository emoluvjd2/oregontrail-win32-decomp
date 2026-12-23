/* Game state shared across segments. MPW C generates different code
   in routines such as PktAddFilter if every variable is declared
   extern. Apple Link -f combines these tentative definitions with
   the storage and initial values supplied by application_data.c.

   Leave the bounds of tables such as legMiles and mapSteps to the
   source file that owns them. With bounds in this header MPW C reuses
   addresses across branches in the map and error handlers. The CD
   computes those addresses only in the branches that need them. */
#ifndef OT_GAME_STATE_H
#define OT_GAME_STATE_H

#include "application.h"

/* Image decompression and palette lookup. */
short fieldMask[8];
short bytesPerGroup[8];
short fieldsPerGroup[8];
short fieldByte[8][8];
short fieldShift[8][8];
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
unsigned char wantedUnitKey[4];
unsigned char wantedUnitSpace[6];
unsigned char wantedAmountKey[4];
unsigned char priceUnitKey[4];
unsigned char priceUnitSpace[6];
unsigned char priceAmountKey[4];
unsigned char stockAmountKey[4];

/* Conversation and wagon messages. */
unsigned char healthyText[12];
unsigned char recipientCount;
unsigned char recipients[maxRecords];
ListHandle talkList;
short talkRows;
short speaker;
Str255 talkPrompt;
Str31 talkLine1;
Str31 talkLine2;

/* Wagon status. */
WagonText wagonText;
unsigned short memberConditions[5];
unsigned short statusSupplies[8];
short statusOccupation;
long statusMoney;
unsigned short statusHealth;
unsigned short statusMembers;
short refreshWagon;
unsigned short statusSlot;
unsigned char supplySpaces[6];
unsigned char nameDash[4];
Boolean refreshingScene;
unsigned char statusSerial;
unsigned char statusBlink;

/* Weather and temperature. */
short displayedWeather;
short displayedTemperature;
RGBColor thermometerColor;

/* Network lobby. */
LobbyEntry listings[60];
unsigned char lobbyCount;
long lobbyTime;
long playerSeen[maxPlayers];
short journeyIndex;

/* Sound effects and playback queue. */
Boolean soundManager3;
SndChannelPtr soundChannel;
short soundResource;
Boolean effectSequence;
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
unsigned char feetText[6];
unsigned char footText[6];

/* Rafting on the Columbia. */
Boolean raftDrowned[5];
Boolean paintSky;
Boolean detailedRaft;
Boolean rockActive[3];
float rockSlope[3];
float rockDrift[3];
short raftPause;
short rockLimit;
short probeX;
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
RGBColor raftWater;
RGBColor raftSky;
RGBColor raftBorder;
RGBColor raftPanel;

/* Party names and control images. */
unsigned char memberSpace[4];
unsigned char leaderSpace[4];
ImageListHandle controlImages;

/* Network packets and retransmission. */
long nextSerial;
short handlerCount;
MessageHandler handlers[12];
unsigned char players;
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
unsigned char packetInitFifth[];
unsigned char packetInitFourth[];
unsigned char packetInitFirst[];
unsigned char filterRoutine[14];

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
signed char monthDays[12];
short precipitation[6][12];
signed char temperatures[6][12];
unsigned char modelInitSecond[];
unsigned char modelInitFirst[];
unsigned char modelInitThird[];
unsigned char modelInitFourth[];

/* Message queues. */
unsigned char emptyParameter[2];
unsigned char releaseRoutine[12];
unsigned char readRoutine[12];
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
unsigned char otherKey[4];
unsigned char localKey[4];
unsigned char personKey[4];
unsigned char wagonKey[4];
unsigned char companionKey[4];
unsigned char leaderKey[4];
unsigned char governmentKey[4];
unsigned char captainKey[4];
unsigned char speedKey[4];
unsigned char durationKey[4];
unsigned char crossingKey[4];
unsigned char trainKey[4];
unsigned char weightKey[4];
unsigned char paymentKey[4];
unsigned char requestedKey[4];
unsigned char secondKey[4];
unsigned char firstKey[4];
unsigned char emptyTradeLabel[2];
unsigned char noteKey[4];
unsigned char numberKey[4];
unsigned char recipientKey[4];
unsigned char itemsKey[4];
unsigned char ruleKey[4];
unsigned char leaveKey[4];
unsigned char groupKey[4];
unsigned char paceKey[4];
unsigned char daysKey[4];
unsigned char dateEnd[4];
unsigned char dateComma[4];
unsigned char dateBullet[4];
unsigned char vanishedKey[4];
unsigned char startingCountKey[4];
unsigned char startKey[4];
unsigned char resumedCountKey[4];
unsigned char resumeKey[4];
unsigned char stopKey[4];
unsigned char rationKey[4];
unsigned char partKey[4];
unsigned char ownerKey[4];
unsigned char possessiveEnding[4];
unsigned char yourWagon[6];
unsigned char pluralKey[4];
unsigned char oneEnding[4];
unsigned char membersEnding[4];
unsigned char lossCountKey[4];

/* Queue and journal errors. */
unsigned char nextRoutine[10];
unsigned char cacheError[];
unsigned char lineError[];
unsigned char offsetError[];
unsigned char dataError[];
unsigned char secondQueueError[];
unsigned char firstQueueError[];

/* Application startup and memory checks. */
Handle memoryReserve;
unsigned char diskWriteError[];
unsigned char diskReadError[];
unsigned char startupThird[];
unsigned char memorySizeError[];
unsigned char heapSizeError[];
unsigned char startupSecond[];
unsigned char startupFirst[];

/* Trail map and travel controls. */
short arrivedLandmark;
MapPath mapPaths[8];
unsigned long sceneSoundTime;
short displayedRations;
short mapMiles;
short displayedPace;
unsigned char emptyArticle[2];
unsigned char articleText[6];

/* Game options and passwords. */
Boolean managementEnabled;
Handle activeListDefinition;
TEHandle passwordEdit;
short passwordField;
Point timeClick;
short huntTimeChoice;
short updateTimeOnly;
Rect speedBox;
Rect huntTimeBox;
Rect timeMenuBox;
short legendNameWidth;

/* Dialog and menu errors. */
char networkAlertError[];
unsigned char passwordInstallError[];
unsigned char installListError[];
unsigned char listInstallError[];
unsigned char highScoreCloseError[];
unsigned char highScoreOpenError[];
unsigned char emptyHint[2];
unsigned char editReleaseError[];
unsigned char editGetError[];

/* Application events. */
short quitting;
short appleEventsAvailable;
GrafPtr priorTrailPort;
Boolean raftPaused;
RgnHandle mouseRegion;
unsigned long nextEventCheck;
unsigned char dataFilesMissing[];
unsigned char getWindowError[];
unsigned char allocateWindowError[];
unsigned char initError[];
unsigned char newMenuBarError[];

/* Bitmap colors, reflection and depth conversion. */
Boolean swapColors;
Boolean reflectImage;
unsigned char replaceTwo;
unsigned char replaceOne;
unsigned char reverseBits[256];
ImageRecord *paletteSource;
unsigned char paletteToNibble[256];
unsigned char convertError[14];
unsigned char imageError[];

/* Hunt conditions and shooting. */
short huntSeconds[6];
Boolean singleHuntScale;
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
RGBColor huntYellow;
RGBColor huntGreen;
RGBColor huntWhite;
RGBColor huntBlue;
RGBColor huntGray;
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
short animalFrameCount[animalTypes];
short animalStartFrames[animalTypes];
short animalEndFrames[animalTypes];
short animalStep[animalTypes];
short animalDelay[animalTypes];
short minimumWeight[animalTypes];
short weightVariation[animalTypes];
unsigned long alertEnd;
CursHandle huntCursor;
long huntNext;
AnimalSheets animalSheets[animalTypes];
unsigned long grazeEnd;
unsigned long animalTick;
unsigned long grazeStart;

/* Hunt results. */
unsigned char huntReturnKey[4];
unsigned char huntUnitKey[4];
unsigned char huntAmountKey[4];
unsigned char huntPartyKey[4];
unsigned char huntFirstValueKey[4];
unsigned char huntFirstNameKey[4];

/* Scores and legends. */
short scoreCategory;
ScoreList legends;

/* System and session settings. */
GrafPtr trailPort;
SysEnvRec systemInfo;
Boolean colorResources;
long powerManager;
long cpuIdle;
long serialPower;
short demonstration;
Boolean effectsEnabled;
Boolean openSavedJourney;
Boolean configCreated;
short registrationState;

/* Current, displayed and saved journeys. */
Model *game;
Model *displayGame;
long modelUpdates;
Model *savedGame;
LobbyMessage lobby;
short activityDepth;
short sessionState;
short previousLandmark;
unsigned char localSlot;
unsigned char sender;
short senderRoute;

/* Route, distances, prices and inventory. */
short trailSceneFrames[];
LegLength legMiles[];
LegLength mapSteps[];
long startingCash[8];
unsigned short basePrices[8];
unsigned char storePercent[];
SupplyLimits supplyLimits;
short talkSlots[];

/* Player preferences and text styles. */
short configMode;
ConfigSettings settings;
ItemStyle welcomeStyle;
ItemStyle lossStyle;
ItemStyle helpStyle;

/* File and picture operations. */
Boolean guardHeap;
unsigned char pictureRoutine[10];
signed char transferStatus;

/* Resume a saved journey. */
RestoredSession *restore;
short resumeSingle;
short resumedJournal;
Ptr restoreGame;
Ptr restoreNames;
TEHandle modelText;
Ptr restoreData;

/* Journal export. */
short exportFile;
short exportVolume;
ListHandle restoreList;
short restoreRow;
unsigned char restoreSlots[maxPlayers];
unsigned char restorePhase;
short restoreCount;
unsigned char lineBreak[4];
unsigned char closeRoutine[];
unsigned char logName[12];
unsigned char exportPrompt[16];
unsigned char exportResourceError[16];

/* Final score and ending pictures. */
short occupationBonus[8];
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
unsigned char healthNoteKey[4];
unsigned char halfBonus[4];
unsigned char moneyPointsKey[4];
unsigned char freshPointsKey[4];
unsigned char foodPointsKey[4];
unsigned char bulletPointsKey[4];
unsigned char clothingPointsKey[4];
unsigned char partPointsKey[4];
unsigned char oxenPointsKey[4];
unsigned char wagonPointsKey[4];
unsigned char oneWagon[4];
unsigned char survivorPointsKey[4];
unsigned char healthKey[4];

/* Display devices and QuickDraw. */
Boolean preferColor;
Boolean hasColorQD;
Boolean hasPaletteExtensions;
Boolean colorDisplay;
GDHandle displayDevice;
short displayDepth;
RGBColor panelOrange;
RGBColor displayColor;

/* Dialog editing and saved bindings. */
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
Handle imageBuffer;
Handle secondBuffer;
ItemHandle displayRoot;
short actionCount;
ItemAction actionQueue[maxActions];
unsigned long lastTick;
short timerCount;
ItemTimer timers[maxTimers];
ImageListHandle frameImages;
Rect displayPanels[14];
ItemHandle trackedItem;
short trackedPart;

/* Display error messages. */
unsigned char emptyParam3[];
unsigned char emptyParam2[];
unsigned char emptyParam1[];
unsigned char emptyParam0[];

/* Game documents. */
SavedJourney *savedJourney;
short gameFile;
FSSpec journeyFile;
FSSpec configPath;
OSType documentType;
unsigned char confirmSavePrompt[24];
unsigned char savePrompt[24];
unsigned char putFileError[16];
unsigned char openPrompt[2];
unsigned char getFileError[16];
unsigned char gameCloseError[];
unsigned char wrongVersionMessage[];
unsigned char loadAllocationError[];
unsigned char savedGameName[];
unsigned char saveAllocationError[];

/* Configuration file and network registration. */
Configuration *config;
short configFile;
unsigned long configModified;
Boolean configEnabled;
unsigned char networkObject[33];
unsigned char networkZone[33];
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
unsigned char configOpenMasterError[12];
unsigned char configDelayError[14];
unsigned char configCreateError[14];
unsigned char configCloseError[];
unsigned char configInitThird[];
unsigned char configInitSecond[];
unsigned char configInitFirst[];

/* Alerts and modal dialogs. */
unsigned char reopenModalError[];
unsigned char emptyTrimmed[2];
unsigned char openModalError[];
unsigned char getAlertError[];
unsigned char centeredAlertError[];

/* Store purchases. */
short order[7];
unsigned char orderItem;
short orderAmount;
short storeMode;
unsigned char noMore[2];

/* Page controls. */
short pageNumber;
short selectedPage;
Boolean pageSound;
unsigned char pageTotalSuffix[8];
unsigned char pageNumberSpace[4];

/* Animation graphics state. */
CGrafPtr savedWorld;
GDHandle savedScreen;
RGBColor surfaceColor;
unsigned char commandError[10];
unsigned char scriptError[10];

/* Title animation and credits. */
Animator titleAnimator;
SpriteFrame *titleFrames;
unsigned long titleTime;
Boolean titleFlag;
ColorSlots colorSlots;
CTabHandle pictureColors;
long slowColorTick;
long fastColorTick;
ImageListHandle titleImages;
unsigned char titleParameter[2];
unsigned char legendParameter[2];
Boolean alternateCredits;

/* About panel and scrolling credits. */
DialogPtr startupDialog;
GrafPtr startupPort;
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
unsigned char setupDialogReleaseError[32];
unsigned char setupDialogGetError[28];

#endif
