/* Application data for the Macintosh diskette and demo.
   The About unit owns the initial application state. The journal and
   trail code own the remaining groups. MPW C emits each unit's local
   strings first, then the global variables in reverse declaration order.
   The original field names and file boundaries are not known. */
#ifndef STARTUP_DATA_H
#define STARTUP_DATA_H

#include "application.h"

/* Startup, journal storage and memory checks. */
unsigned char cacheError[18] = "\pInitMessagePanel";
unsigned char lineError[18] = "\pInitMessagePanel";
unsigned char offsetError[18] = "\pInitMessagePanel";
unsigned char dataError[18] = "\pInitMessagePanel";
unsigned char secondQueueError[18] = "\pInitMessagePanel";
unsigned char firstQueueError[18] = "\pInitMessagePanel";
Handle memoryReserve;
unsigned char diskWriteError[12] = "\pDiskError";
unsigned char diskReadError[12] = "\pDiskError";
unsigned char startupThird[14] = "\pMECCStartUp3";
unsigned char memorySizeError[10] = "\pMemSize";
unsigned char heapSizeError[10] = "\pHeapSize";
unsigned char startupSecond[14] = "\pMECCStartUp2";
unsigned char startupFirst[14] = "\pMECCStartUp1";

/* Map positions, trail captions and travel settings. */
short arrivedLandmark = -1;
MapPath mapPaths[8];
short displayedRations;
short mapMiles;
short displayedPace;
unsigned char emptyArticle[2];
unsigned char articleText[6] = "\pthe ";

/* Preferences, menus and password fields. */
Boolean managementEnabled;
Handle activeListDefinition;
TEHandle passwordEdit;
short passwordField;
Point timeClick;
short huntTimeChoice;
short updateTimeOnly;
Rect speedBox = { 37, 41, 111, 173 };
Rect huntTimeBox = { 130, 8, 150, 194 };
Rect timeMenuBox;
short legendNameWidth;

/* Menu, password and high score diagnostics. */
char networkAlertError[] = "NetworkAlert";
unsigned char passwordInstallError[12] = "\pPWInstall";
unsigned char installListError[14] = "\pInstallList";
unsigned char listInstallError[14] = "\pLInstallList";
unsigned char highScoreCloseError[12] = "\pHSDialog()";
unsigned char highScoreOpenError[12] = "\pHSDialog()";
unsigned char emptyHint[2];
unsigned char editReleaseError[28] = DISK_MESSAGE(editReleaseError);
unsigned char editGetError[24] = DISK_MESSAGE(editGetError);

/* Application events and the main window. */
short quitting;
short appleEventsAvailable;
GrafPtr priorTrailPort;
Boolean raftPaused;
RgnHandle mouseRegion;
unsigned long nextEventCheck;
unsigned char getWindowError[14] = "\pGetNewWindow";
unsigned char allocateWindowError[16] = "\pAllocateWindow";
unsigned char initError[8] = "\pInit1";
unsigned char newMenuBarError[12] = "\pGetNewMBar";

/* Bitmap reflection and conversion to the current screen depth. */
Boolean swapColors;
Boolean reflectImage;
unsigned char replaceTwo;
unsigned char replaceOne;
unsigned char reverseBits[256];
ImageRecord *paletteSource;
unsigned char paletteToNibble[256] = { DISK_PALETTE(paletteToNibble) };
unsigned char convertError[14] = "\pPMap256To16";
unsigned char imageError[14] = "\pImagToBitMap";

/* Hunt conditions, scene selection and duration. */
short huntSeconds[] = { 20, 30, 45, 60, 90, 120 };
short animalChance[animalTypes];
Boolean huntMasked[animalTypes + 1][sceneryFrames];
Boolean huntLoaded[animalTypes + 1];
Boolean hunting;
Boolean repaintHunt;
Boolean huntGrass;
Boolean huntWinter;
Boolean huntWater;
Boolean huntWest;
short huntRegion;
short animalCount;
short huntHits;
short huntChanceTotal;
short foodBroughtBack;
short bulletsUsed;
short foodShot;
short huntSnow;
RGBColor huntSky;
RGBColor huntGround;
unsigned short lastHuntMile;
short huntCarryLimit;
RGBColor huntYellow = { 0xff00, 0xf66d, 0x8997 };
RGBColor huntGreen = { 0, 0xc900, 0x1b00 };
RGBColor huntWhite = { 0xffff, 0xffff, 0xffff };
RGBColor huntBlue = { 0x2600, 0xc900, 0xff00 };
RGBColor huntGray = { 0xb0a4, 0xb0a4, 0xb0a4 };
short huntDuration;
unsigned long huntEnd;

/* Animals, masks and scoring for the current hunt. */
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

/* Timing, movement and weight by species. */
short animalFrameCount[animalTypes] = { 5, 4, 3, 3, 4, 5, 4 };
short animalEndFrames[animalTypes] = { 2, 2, 1, 1, 2, 2, 2 };
short animalStep[animalTypes] = { 3, 8, 9, 7, 6, 4, 10 };
short animalDelay[animalTypes] = { 3, 2, 2, 2, 2, 2, 2 };
short minimumWeight[animalTypes] = { 250, 35, 1, 1, 175, 90, 20 };
short weightVariation[animalTypes] = { 270, 25, 2, 1, 180, 30, 10 };
CursHandle huntCursor;
unsigned long huntNext;
ImageListHandle huntScenery;
AnimalSheets animalSheets[animalTypes];

/* Substitutions used when reporting the return from a hunt. */
unsigned char huntReturnKey[4] = "\p^0";
unsigned char huntUnitKey[4] = "\p^2";
unsigned char huntAmountKey[4] = "\p^1";
unsigned char huntPartyKey[4] = "\p^0";
unsigned char huntFirstValueKey[4] = "\p^1";
unsigned char huntFirstNameKey[4] = "\p^0";

/* Legends and high scores. */
short scoreCategory;
ScoreList legends;

/* System capabilities, sound and saved game preferences. */
GrafPtr trailPort;
SysEnvRec systemInfo;
Boolean hasColorFile;
long powerManager;
long cpuIdle;
long serialPower;
short demonstration;
Boolean effectsEnabled = true;
Boolean openSavedJourney;
Boolean configCreated;

/* Current, displayed and saved journeys. */
Model *game;
Model *displayGame;
long modelUpdates;
Model *savedGame;
LobbyMessage lobby;
short activityDepth;
short sessionState;
short previousLandmark = -2;
unsigned char localSlot;
unsigned char sender;
short senderRoute;

/* Landmark distances, map steps, store prices and inventory limits. */
short trailSceneFrames[trailStopCount] = { 0, 13, 13, 1, 2, 3, 4, 5, 6, 13, 7, 8, 13, 9, 10, 11, 12, 14 };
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
unsigned short basePrices[] = { 2000, 1000, 200, 1000, 1000, 1000, 20 };
unsigned char storePercent[] = { 100, 100, 100, 125, 125, 150, 150, 150, 175, 175, 175, 200, 200, 225, 250, 250, 250, 250 };
unsigned short supplyLimits[] = { 40, 50, 1980, 3, 3, 3, 2000 };
short talkSlots[maxRecords];

/* Player preferences and text styles. */
short configMode;
ConfigSettings settings;
ItemStyle welcomeStyle = { 6322, bold, srcOr, 14, 0 };
ItemStyle lossStyle = { 6322, normal, srcOr, 12, 0 };
ItemStyle helpStyle = { 6322, bold, srcOr, 12, 0 };
unsigned char pictureRoutine[] = "\pPictProc";
signed char transferStatus = -3;

/* Restoring a saved journey and its party names. */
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
unsigned char lineBreak[4] = "\p\n";
unsigned char closeRoutine[12] = "\pCloseFile";
unsigned char logName[12] = DISK_MESSAGE(logName);
unsigned char exportPrompt[16] = DISK_MESSAGE(exportPrompt);
unsigned char exportResourceError[16] = "\pSaveGameGetRes";

/* Occupation and survival points. */
short occupationBonus[8] = { 2, 4, 4, 2, 6, 3, 5, 7 };
long endingScore;
short deathDelay;
short firstLeader;

/* Substitutions for the final score. */
unsigned char healthNoteKey[4] = "\p^0";
unsigned char halfBonus[4] = "\p.5";
unsigned char moneyPointsKey[4] = "\p^1";
unsigned char foodPointsKey[4] = "\p^1";
unsigned char bulletPointsKey[4] = "\p^1";
unsigned char clothingPointsKey[4] = "\p^1";
unsigned char partPointsKey[4] = "\p^1";
unsigned char oxenPointsKey[4] = "\p^1";
unsigned char wagonPointsKey[4] = "\p^1";
unsigned char oneWagon[4] = "\p1";
unsigned char survivorPointsKey[4] = "\p^1";
unsigned char healthKey[4] = "\p^0";

/* Display devices and QuickDraw capabilities. */
Boolean preferColor;
Boolean displayHasColorQD;
Boolean hasPaletteExtensions;
Boolean colorDisplay;
GDHandle displayDevice;
short displayDepth = 1;
RGBColor panelOrange = { 0xf500, 0x9600, 0x1a00 };
RGBColor displayColor = { 0xff00, 0xf66d, 0x8997 };

/* Active dialog bindings and the previous ones to restore on exit. */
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

/* Decompression buffers, window actions and timers. */
Handle imageBuffer;
Handle secondBuffer;
ItemHandle displayRoot;
short actionCount;
ItemAction actionQueue[maxActions];
unsigned long lastTick;
short timerCount;
ItemTimer timers[maxTimers];
ImageListHandle frameImages;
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
unsigned char emptyParam3[2] = "\p";
unsigned char emptyParam2[2] = "\p";
unsigned char emptyParam1[2] = "\p";
unsigned char emptyParam0[2] = "\p";

/* Game documents and file dialog prompts. */
SavedJourney *savedJourney;
short gameFile = -1;
FSSpec journeyFile;
FSSpec configPath;
OSType documentType;
unsigned char confirmSavePrompt[24] = DISK_MESSAGE(confirmSavePrompt);
unsigned char savePrompt[24] = DISK_MESSAGE(savePrompt);
unsigned char putFileError[16] = "\pDisplayPutFile";
unsigned char openPrompt[2];
unsigned char getFileError[16] = "\pDisplayGetFile";
unsigned char gameCloseError[16] = "\pGameCloseFile";
unsigned char wrongVersionMessage[55] = DISK_MESSAGE(wrongVersionMessage);
unsigned char loadAllocationError[16] = "\pLoadGameAlloc";
unsigned char savedGameName[12] = DISK_MESSAGE(savedGameName);
unsigned char saveAllocationError[16] = "\pSaveGameAlloc";

/* Configuration file and network registration. */
Configuration *config;
short configFile = -1;
unsigned long configModified;
char selfSendEnabled = 1;
Str32 networkObject = "\p=";
Str32 networkZone = "\p*";
ATPParamBlock configResponse;
MPPParamBlock configName;
ATPParamBlock configRequest;
long configA5;
Ptr configPacket;
Ptr registeredName;
EntityName *serviceName;
Boolean serviceFound;
AddrBlock serviceAddress;
BDSElement configReply;
Boolean configLocked;
unsigned long configLockTick;
Boolean configPending;
unsigned long configTick;
Boolean configReady;

/* Configuration and dialog diagnostics. */
unsigned char configOpenMasterError[12] = "\pOpenMaster";
unsigned char configDelayError[14] = "\pMasterDelay";
unsigned char configCreateError[14] = "\pConfCreate1";
unsigned char configCloseError[16] = "\pConfCloseFile";
unsigned char configInitThird[12] = "\pConfInit3";
unsigned char configInitSecond[12] = "\pConfInit2";
unsigned char configInitFirst[12] = "\pConfInit1";
unsigned char emptyTrimmed[2] = "\p";
unsigned char openModalError[18] = "\pOpenModalDialog";
unsigned char getAlertError[10] = "\pGetAlert";
unsigned char centeredAlertError[16] = "\pDCenteredAlert";

/* Store purchases and page controls. */
short order[supplyCount];
unsigned char orderItem;
short orderAmount;
unsigned short storeMode;
unsigned char noMore[2] = "\p";
short pageNumber = 1;
short selectedPage;
unsigned char pageTotalSuffix[8] = DISK_MESSAGE(pageTotalSuffix);
unsigned char pageNumberSpace[4] = "\p  ";

/* Animation graphics and drawing state. */
CGrafPtr savedWorld;
GDHandle savedScreen;
RGBColor surfaceColor = { 0xff00, 0xf66d, 0x8997 };
unsigned char commandError[10] = "\pScriptor";
unsigned char scriptError[10] = "\pScriptor";

/* Title animation, cycling colors and credits. */
Animator titleAnimator;
SpriteFrame *titleFrames;
long nextTitleTick;
short minimumDelay[maxTitleSprites];
short delayRange[maxTitleSprites];
unsigned char frameInterval[maxTitleSprites];
short waitTicks[maxTitleSprites];
short remainingCycles[maxTitleSprites];
signed char direction[maxTitleSprites];
signed char cyclesPerRun[maxTitleSprites];
unsigned char titleCount;
long slowColorTick;
long fastColorTick;
ColorSpec pictureColors[18];
RGBColor blackColorValue = { 0, 0, 0 };
ImageListHandle titleImages;
unsigned char titleParameter[2] = "\p";
unsigned char legendParameter[2] = "\p";

/* The color picture, version line and registration fields are shared
   by the splash screen and About box. GetDItem fills these together. */
Handle aboutHandle;
Rect aboutBounds;
short aboutKind;
short showSystemInfo;
Rect creditArea;
short diskLocked;
short applicationLocked;
short applicationFile;
short applicationVolume;

/* Personalize still sets showOwner as in the older About dialog.
   This version always fills in the four registration fields. */
short showOwner;
Str255 applicationName;

#endif
