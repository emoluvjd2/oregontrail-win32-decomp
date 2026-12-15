#include <Types.h>
#include <Quickdraw.h>

/*
 * Globals used by Macintosh routines still being recovered. Each value has
 * a distinct A5 reference on the disc, including the duplicated messages.
 * Move each definition into its owning unit when that routine is recovered.
 * The script checks both the original access and the compiled declaration.
 */


/* Numbered pages */
unsigned char pageNumberSpace[4] = "\p  ";
unsigned char pageTotalSuffix[8] = "\p of 73";
short pageNumber = 1;

/* Dialog and network configuration errors */
unsigned char centeredAlertError[16] = "\pDCenteredAlert";
unsigned char getAlertError[10] = "\pGetAlert";
unsigned char openModalError[18] = "\pOpenModalDialog";
unsigned char reopenModalError[18] = "\pOpenModalDialog";
unsigned char configInitFirst[12] = "\pConfInit1";
unsigned char configInitSecond[12] = "\pConfInit2";
unsigned char configInitThird[12] = "\pConfInit3";
unsigned char configCloseError[16] = "\pConfCloseFile";
unsigned char configCreateError[14] = "\pConfCreate1";
unsigned char configDelayError[14] = "\pMasterDelay";
unsigned char configOpenMasterError[12] = "\pOpenMaster";
unsigned char networkZone[33] = "\p*";
unsigned char networkObject[33] = "\p=";
Boolean configEnabled = 1;
short configFile = -1;

/* Main3 save and restore dialogs */
unsigned char saveAllocationError[16] = "\pSaveGameAlloc";
unsigned char savedGameName[12] = "\pSaved Game";
unsigned char loadAllocationError[16] = "\pLoadGameAlloc";
unsigned char wrongVersionMessage[56] = CD_MESSAGE(wrongVersionMessage);
unsigned char gameCloseError[16] = "\pGameCloseFile";
unsigned char getFileError[16] = "\pDisplayGetFile";
unsigned char putFileError[16] = "\pDisplayPutFile";
unsigned char savePrompt[24] = "\pSave current game as:";
unsigned char confirmSavePrompt[24] = "\pSave current game as:";
short gameFile = -1;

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
RGBColor panelOrange = { 0xf500, 0x9600, 0x1a00 };

/* Journal export, multiplayer status and trail animation */
unsigned char exportResourceError[16] = "\pSaveGameGetRes";
unsigned char exportPrompt[16] = "\pExport log to:";
unsigned char logName[12] = "\pTrail Log";
short exportFile = -1;
signed char transferStatus = -3;
short trailSceneFrames[18] = { 0, 13, 13, 1, 2, 3, 4, 5, 6, 13, 7, 8, 13, 9, 10, 11, 12, 14 };
unsigned char huntFirstNameKey[4] = "\p^0";
unsigned char huntFirstValueKey[4] = "\p^1";
unsigned char huntPartyKey[4] = "\p^0";
unsigned char huntAmountKey[4] = "\p^1";
unsigned char huntUnitKey[4] = "\p^2";
unsigned char huntReturnKey[4] = "\p^0";

/* Hunt animal order differs from Windows. The last slot has zero weight. */
short weightVariation[11] = { 270, 25, 2, 1, 180, 30, 10, 3, 1, 1, 0 };
short minimumWeight[11] = { 250, 35, 1, 1, 175, 90, 20, 2, 1, 1, 0 };
short animalDelay[11] = { 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2 };
short animalStep[11] = { 3, 8, 9, 7, 6, 4, 10, 8, 8, 8, 5 };
short animalEndFrames[11] = { 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 0 };
short animalStartFrames[11] = { 3, 4, 0, 0, 4, 0, 3, 0, 0, 0, 0 };
short animalFrameCount[11] = { 8, 8, 4, 4, 8, 9, 7, 11, 5, 11, 5 };
RGBColor huntGray = { 0xb0a4, 0xb0a4, 0xb0a4 };
RGBColor huntBlue = { 0x2600, 0xc900, 0xff00 };
RGBColor huntWhite = { 0xffff, 0xffff, 0xffff };
RGBColor huntGreen = { 0, 0xc900, 0x1b00 };
RGBColor huntYellow = { 0xff00, 0xf66d, 0x8997 };
Boolean huntMovementPaused = 1;
short huntSeconds[6] = { 20, 30, 45, 60, 90, 120 };

/* Display converts pairs of indexed pixels to a packed four-bit image.
 * The first lookup supplies the high nibble, the second the low nibble. */
unsigned char paletteToNibble[256] = {
     0, 12, 12,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1, 15,
     0,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  1, 15,
     0,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  5, 15,
     6,  9,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  5, 15,
     6,  9,  4,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5, 15,
     0,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,
     0,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  3,  5,
     0,  6,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,
     0,  8, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11,
     0,  8, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11,
     0,  8, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 15,
     0, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,  1,
     0, 13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14,  0,
    12, 12, 12, 12, 12, 12, 12, 12,  1,  0,  8,  8,  7,  7,  7,  3,
     3,  3, 12, 10, 10, 10, 10, 12, 12, 12, 12, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15
};

/* Startup, management dialogs and resource diagnostics */
unsigned char newMenuBarError[12] = "\pGetNewMBar";
unsigned char initError[8] = "\pInit1";
unsigned char allocateWindowError[16] = "\pAllocateWindow";
unsigned char getWindowError[14] = "\pGetNewWindow";
unsigned char dataFilesMissing[30] = CD_MESSAGE(dataFilesMissing);
unsigned char editGetError[24] = "\pEDialog - Get Resource";
unsigned char editReleaseError[28] = "\pEDialog - Release Resource";
unsigned char highScoreOpenError[12] = "\pHSDialog()";
unsigned char highScoreCloseError[12] = "\pHSDialog()";
unsigned char listInstallError[14] = "\pLInstallList";
unsigned char installListError[14] = "\pInstallList";
unsigned char passwordInstallError[12] = "\pPWInstall";
char networkAlertError[] = "NetworkAlert";
Rect networkStatusBox = { 130, 8, 150, 194 };
Rect networkListBox = { 37, 41, 111, 173 };
unsigned char articleText[6] = "\pthe ";
unsigned char startupFirst[14] = "\pMECCStartUp1";
unsigned char startupSecond[14] = "\pMECCStartUp2";
unsigned char heapSizeError[10] = "\pHeapSize";
unsigned char memorySizeError[10] = "\pMemSize";
unsigned char startupThird[14] = "\pMECCStartUp3";
unsigned char diskReadError[12] = "\pDiskError";
unsigned char diskWriteError[12] = "\pDiskError";
unsigned char modelInitFourth[12] = "\pModelInit4";
unsigned char modelInitThird[12] = "\pModelInit3";
unsigned char modelInitFirst[12] = "\pModelInit1";
unsigned char modelInitSecond[12] = "\pModelInit2";
unsigned char packetInitFirst[10] = "\pPktInit1";
unsigned char packetInitFourth[10] = "\pPktInit4";
unsigned char packetInitFifth[10] = "\pPktInit5";
short soundResource = -1;

/* Main2 health reports and replacement keys */
unsigned char healthyText[12] = "\p healthy ";
unsigned char healthNameKey[4] = "\p^0";
unsigned char healthValueKey[4] = "\p^2";
unsigned char healthDetailSpace[6] = "\p ^3";
unsigned char healthDetailKey[4] = "\p^3";
unsigned char journeyNameKey[4] = "\p^0";
unsigned char journeyValueSpace[6] = "\p ^1";
unsigned char journeyValueKey[4] = "\p^1";
