/* Main3 handles menus and Finder requests, the trail map and its
   controls, stores, and the return from hunting and rafting. */
#include <AppleTalk.h>
#include <Dialogs.h>
#include <Errors.h>
#include <Files.h>
#include <Memory.h>
#include <OSUtils.h>
#include <Resources.h>
#include <StandardFile.h>
#include <ToolUtils.h>
#include <Menus.h>
#include <Desk.h>
#include <SegLoad.h>
#include <AppleEvents.h>
#include "items.h"
#include "wagon.h"

#pragma segment Main3

enum { journeyVersion = 2, journalBytes = 10 * 1024 };
enum { maximumAttempts = 10, retryTicks = 30 };
enum { applicationStrings = 3000, writeProtectedMessage = 17 };
enum { standardOpenDialog = -6042, standardSaveDialog = -6043 };
enum { openDialogID = -4000, saveDialogID = -3999 };
enum { systemSeven = 0x0700 };

typedef struct {
    unsigned char *firstMessage, *endMessages;
    short indexCount, discardedBytes, discardedEntries;
    short discardedLines, previousLine, messageCount;
    short *entryOffsets;
    short totalLines;
    short *entryLines;
    long lastDate;
} JournalState;

JournalState journalState;

unsigned char *journalData;
Model *displayGame, *game, *savedGame;
short previousLandmark = -2;
SysEnvRec systemInfo;
FSSpec journeyFile;
OSType documentType;
Boolean openSavedJourney;

void ReportError(short code, const unsigned char *routine);
void ReportFileError(short error, Boolean fatal);
void ShowWarning(Str255 text);
short GameRandom(short limit);
pascal void CopyString(const unsigned char *source, unsigned char *destination);

enum { wagonShopping = 32, broadcast = 255, partySize = 5 };
enum { traveling = 2, finishedRafting = 32 };
enum { huntingStrings = 3022, storeStrings = 3024, raftingStrings = 3026 };
enum { noticeStyle = 0x010a, noticeDialog = 6320, huntResultsDialog = 6340 };

void QueueAction(ItemAction);
void CloseAction(ItemAction);
void SetItemHandler(ItemHandle, short, ItemAction, unsigned long);
short UseItemStyle(ItemHandle, ItemStyle *);
void StartTimer(ItemHandle, unsigned long ticks);
void StopTimer(ItemHandle);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
void OpenTrail(void);
short CountFlags(const Model *, short, unsigned char, unsigned char);
void BroadcastTrailAction(unsigned char action, unsigned char detail);
void BeginHunt(void);
pascal void NumToString(long number, Str255 text);
pascal void AppendString(ConstStr255Param suffix, Str255 text);
pascal Boolean ReplaceString(ConstStr255Param key, Str255 text, ConstStr255Param value);

unsigned short storeMode;
unsigned char localSlot;
unsigned long BuySupplies(ItemHandle, ItemEvent *);
unsigned long StoreUnavailable(ItemHandle, ItemEvent *);

/* Independence and the six forts have stores. An approaching
   wagon must finish the leg before it can buy supplies. */
void VisitStore(void)
{
    signed char stop;
    Boolean available;

    stop = displayGame->landmark + 1;
    if (displayGame->milesLeft != 0 || (stop != 0 && stop != 3 && stop != 5
        && stop != 8 && stop != 11 && stop != 13 && stop != 15))
        available = false;
    else
        available = true;
    if (available) {
        storeMode = 0;
        QueueAction(BuySupplies);
    } else
        QueueAction(StoreUnavailable);
}

/* The store and other trail warnings share a dialog. Supply the
   store message before the dialog is created. */
unsigned long StoreUnavailable(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, storeStrings, 1);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(noticeStyle, noticeDialog);
    case clickItem:
        ClearDialogKeys();
        CloseAction(StoreUnavailable);
        OpenTrail();
        return 1;
    }
    return 0;
}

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

SavedJourney *savedJourney;
short gameFile = -1;
unsigned char saveAllocationError[];
unsigned char savedGameName[];
unsigned char loadAllocationError[];
unsigned char gameCloseError[];
unsigned char getFileError[16] = "\pDisplayGetFile";
unsigned char openPrompt[2];
unsigned char putFileError[16] = "\pDisplayPutFile";
unsigned char savePrompt[24] = DISK_MESSAGE(savePrompt);
unsigned char confirmSavePrompt[24] = DISK_MESSAGE(confirmSavePrompt);

void CloseGameFile(void);
short WriteSavedGame(void);
short OpenGameFile(void);
short ReadGameData(void);
short WriteGameData(void);
void GameWriteError(short error);
Boolean ChooseSavedGame(StandardFileReply *);
Boolean ChooseSaveName(StandardFileReply *);
void GetFileLocation(SFReply *, StandardFileReply *);
void CenterDialogBounds(Rect *);

/* Save the last complete model. On a failed write, return to the
   file chooser so the player can try another disk. */
short SaveJourney(void)
{
    StandardFileReply reply;
    Boolean done;
    short saved;

    done = false;
    while (!done) {
        reply.sfFile = journeyFile;
        if (!ChooseSaveName(&reply))
            return 0;
        journeyFile = reply.sfFile;
        savedJourney = 0;
        savedJourney = (SavedJourney *)NewPtr(sizeof(SavedJourney));
        if (!savedJourney)
            ReportError(MemError(), saveAllocationError);
        savedJourney->signature = 'MECC';
        savedJourney->version = journeyVersion;
        CopyString(savedGameName, savedJourney->name);
        savedJourney->landmark = previousLandmark;
        savedJourney->model = *savedGame;
        savedJourney->journal = journalState;
        if (!WriteSavedGame()) {
            done = true;
            saved = 1;
        }
    }
    if (savedJourney)
        DisposPtr((Ptr)savedJourney);
    return saved;
}

/* The Finder supplies the FSSpec directly on an Open Documents event.
   Clear the transient game flags before the restored model goes live. */
short LoadJourney(void)
{
    StandardFileReply reply;
    short i, error;

    if (!openSavedJourney) {
        if (ChooseSavedGame(&reply)) {
            journeyFile = reply.sfFile;
            documentType = reply.sfType;
        } else
            return 0;
    }
    savedJourney = 0;
    savedJourney = (SavedJourney *)NewPtr(sizeof(SavedJourney));
    if (!savedJourney)
        ReportError(MemError(), loadAllocationError);
    OpenGameFile();
    error = ReadGameData();
    if (error != noErr) {
        if (savedJourney)
            DisposPtr((Ptr)savedJourney);
        return 0;
    }
    CloseGameFile();
    /* A version 1 save lacks the wagon routing fields. Reject
       it before copying its records into the live model. */
    if (savedJourney->version != journeyVersion) {
        if (savedJourney)
            DisposPtr((Ptr)savedJourney);
        ShowWarning(DISK_MESSAGE(wrongVersionMessage));
        openSavedJourney = false;
        return 0;
    }
    openSavedJourney = false;
    previousLandmark = savedJourney->landmark;
    savedJourney->model.flags = 0;
    for (i = 0; i < savedJourney->model.slotCount; ++i) {
        if (savedJourney->model.slots[i] != 255) {
            savedJourney->model.records[i].wagonFlags = 0;
            savedJourney->model.records[i].extraFlags = 0;
        }
    }
    *game = savedJourney->model;
    journalState = savedJourney->journal;
    if (savedJourney)
        DisposPtr((Ptr)savedJourney);
    return 1;
}

/* ioFlFndrInfo holds the Finder's file type and creator codes.
   The file dialog hides a file when this filter returns true. */
pascal Boolean ExcludeFile(ParmBlkPtr file)
{
    Boolean matches;

    matches = file->fileParam.ioFlFndrInfo.fdType == 'ORDC' &&
              file->fileParam.ioFlFndrInfo.fdCreator == 'ORGN';
    return !matches;
}

void CloseGameFile(void)
{
    if (gameFile == -1)
        ReportError(rfNumErr, gameCloseError);
    FSClose(gameFile);
    FlushVol(0, journeyFile.vRefNum);
    gameFile = -1;
}

/* Replace the destination and set its size to the fixed record
   plus the full journal buffer. Delete a failed write on the way out. */
short WriteSavedGame(void)
{
    short error;
    ParamBlockRec request;

    HDelete(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
    error = HCreate(journeyFile.vRefNum, journeyFile.parID, journeyFile.name, 'ORGN', 'ORDC');
    if (!error) {
        if (!OpenGameFile()) {
            request.ioParam.ioCompletion = 0;
            request.ioParam.ioRefNum = gameFile;
            request.ioParam.ioMisc = (Ptr)(sizeof(SavedJourney) + journalBytes);
            error = PBSetEOF(&request, false);
            if (error != noErr)
                ReportFileError(error, false);
        }
    } else
        ReportFileError(error, false);
    if (!error)
        error = WriteGameData();
    if (gameFile != -1)
        CloseGameFile();
    if (error != noErr)
        HDelete(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
    return error;
}

/* Retry contention with a random delay. For a permission error,
   try unlocking the file before opening it again. */
short OpenGameFile(void)
{
    short error, attempts;
    long ticks;

    attempts = maximumAttempts;
    while (attempts > 0) {
        error = HOpen(journeyFile.vRefNum, journeyFile.parID, journeyFile.name,
                      fsRdWrPerm, &gameFile);
        if (!error)
            attempts = 0;
        else {
            attempts--;
            switch (error) {
            case permErr:
                error = HRstFLock(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
                if (error != noErr)
                    attempts = 0;
                break;
            case opWrErr:
                Delay(retryTicks + GameRandom(retryTicks), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error != noErr)
        ReportFileError(error, false);
    return error;
}

/* Read the fixed records first. The following bytes contain the
   journal entries, including the unused portion of their buffer. */
short ReadGameData(void)
{
    short error;
    ParamBlockRec request;

    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = gameFile;
    request.ioParam.ioBuffer = (Ptr)savedJourney;
    request.ioParam.ioReqCount = sizeof(SavedJourney);
    request.ioParam.ioPosMode = fsFromStart;
    request.ioParam.ioPosOffset = 0;
    error = PBRead(&request, false);
    if (error != noErr) {
        ReportFileError(error, false);
        return error;
    }
    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = gameFile;
    request.ioParam.ioBuffer = (Ptr)journalData;
    request.ioParam.ioReqCount = journalBytes;
    request.ioParam.ioPosMode = fsFromMark;
    request.ioParam.ioPosOffset = 0;
    error = PBRead(&request, false);
    if (error != noErr)
        ReportFileError(error, false);
    return error;
}

/* A write-protected disk must be released before retrying. The
   second write continues from the first and controls the retry. */
short WriteGameData(void)
{
    short error;
    ParamBlockRec request;

    do {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = gameFile;
        request.ioParam.ioBuffer = (Ptr)savedJourney;
        request.ioParam.ioReqCount = sizeof(SavedJourney);
        request.ioParam.ioPosMode = fsFromStart;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error != noErr)
            GameWriteError(error);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = gameFile;
        request.ioParam.ioBuffer = (Ptr)journalData;
        request.ioParam.ioReqCount = journalBytes;
        request.ioParam.ioPosMode = fsFromMark;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error != noErr) {
            GameWriteError(error);
            if (error != wPrErr) {
                ReportFileError(error, false);
                return error;
            }
        }
    } while (error != noErr);
    return error;
}

/* Eject a write-protected disk so the player can unlock it before
   the next write attempt. */
void GameWriteError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != wPrErr)
        ReportFileError(error, false);
    else {
        GetIndString(text, applicationStrings, writeProtectedMessage);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = journeyFile.vRefNum;
        PBEject(&request);
        ShowWarning(text);
    }
}

/* System 7 supplies Standard File. Older systems return an SFReply
   with a working directory number instead of a volume and parent ID. */
Boolean ChooseSavedGame(StandardFileReply *reply)
{
    Point where;
    SFReply oldReply;
    Rect *bounds;
    Handle dialog;

    /* Center the dialog resource for the installed system. The older
       file picker also needs the top left corner passed explicitly. */
    if (systemInfo.systemVersion >= systemSeven)
        dialog = GetResource('DLOG', standardOpenDialog);
    else
        dialog = GetResource('DLOG', openDialogID);
    if (!dialog)
        ReportError(ResError(), getFileError);
    HLock(dialog);
    bounds = (Rect *)*dialog;
    CenterDialogBounds(bounds);
    HUnlock(dialog);
    where.v = bounds->top;
    where.h = bounds->left;
    if (systemInfo.systemVersion >= systemSeven)
        StandardGetFile((FileFilterProcPtr)ExcludeFile, -1, 0, reply);
    else {
        SFGetFile(where, openPrompt, (FileFilterProcPtr)ExcludeFile, -1, 0, 0, &oldReply);
        GetFileLocation(&oldReply, reply);
    }
    return reply->sfGood;
}

/* Offer the current journey name as the default. On older systems
   convert the reply before passing it back to the writer. */
Boolean ChooseSaveName(StandardFileReply *reply)
{
    Point where;
    SFReply oldReply;
    Rect *bounds;
    Handle dialog;

    if (systemInfo.systemVersion >= systemSeven)
        dialog = GetResource('DLOG', standardSaveDialog);
    else
        dialog = GetResource('DLOG', saveDialogID);
    if (!dialog)
        ReportError(ResError(), putFileError);
    HLock(dialog);
    bounds = (Rect *)*dialog;
    CenterDialogBounds(bounds);
    HUnlock(dialog);
    where.v = bounds->top;
    where.h = bounds->left;
    if (systemInfo.systemVersion >= systemSeven)
        StandardPutFile(savePrompt, reply->sfFile.name, reply);
    else {
        SFPutFile(where, confirmSavePrompt, reply->sfFile.name, 0, &oldReply);
        GetFileLocation(&oldReply, reply);
    }
    return reply->sfGood;
}

/* An old Standard File reply identifies a working directory.
   Expand it to the volume and parent folder required by an FSSpec. */
void GetFileLocation(SFReply *oldReply, StandardFileReply *reply)
{
    OSErr error;
    long process;

    reply->sfGood = oldReply->good;
    reply->sfReplacing = oldReply->copy;
    reply->sfType = oldReply->fType;
    error = GetWDInfo(oldReply->vRefNum, &reply->sfFile.vRefNum,
                      &reply->sfFile.parID, &process);
    BlockMove((Ptr)oldReply->fName, (Ptr)reply->sfFile.name, oldReply->fName[0] + 1);
    reply->sfScript = -1;
    reply->sfFlags = 0;
    reply->sfIsFolder = false;
    reply->sfIsVolume = false;
    reply->sfReserved1 = 0;
    reply->sfReserved2 = 0;
}

unsigned char saveAllocationError[16] = "\pSaveGameAlloc";
unsigned char savedGameName[12] = DISK_MESSAGE(savedGameName);
unsigned char loadAllocationError[16] = "\pLoadGameAlloc";
unsigned char gameCloseError[16] = "\pGameCloseFile";

/* On the return from the hunt, distinguish the carrying limit from
   the amount of space still available in the wagon. */
short foodShot, bulletsUsed, foodBroughtBack, huntCarryLimit;
Boolean hunting;
unsigned char huntFirstNameKey[4] = "\p^0";
unsigned char huntFirstValueKey[4] = "\p^1";
unsigned char huntPartyKey[4] = "\p^0";
unsigned char huntAmountKey[4] = "\p^1";
unsigned char huntUnitKey[4] = "\p^2";
unsigned char huntReturnKey[4] = "\p^0";

void CloseHunt(void);
unsigned long HuntNearTown(ItemHandle, ItemEvent *);
unsigned long HuntNoBullets(ItemHandle, ItemEvent *);
unsigned long DrawHuntResults(ItemHandle, ItemEvent *);

/* Hunting is available between stops to a lone wagon with ammunition.
   If a conflicting activity is still running, beep instead. */
void HuntRequest(void)
{
    Record *party;

    if (displayGame->milesLeft == 0)
        QueueAction(HuntNearTown);
    else if (displayGame->count == 1) {
        party = &displayGame->records[displayGame->slots[localSlot]];
        if (party->supplies[ammunition] <= 0) {
            hunting = false;
            QueueAction(HuntNoBullets);
        } else if (CountFlags(displayGame, -1, 240, 2))
            SysBeep(1);
        else {
            game->flags &= ~traveling;
            BroadcastTrailAction(3, 0);
            hunting = true;
            BeginHunt();
        }
    }
}

/* A click or a ten-second timeout (600 ticks) closes the report.
   Release the hunt resources when the dialog closes. */
unsigned long HuntResults(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemHandler(item, 3, DrawHuntResults, 0);
            StartTimer(item, 600);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(noticeStyle, huntResultsDialog);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        ClearDialogKeys();
        StopTimer(item);
        CloseHunt();
        UnloadSeg(BeginHunt);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Choose the report for all the meat, the carrying limit, or less
   than that limit. Only the latter two need a separate amount carried. */
unsigned long DrawHuntResults(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    Str255 pounds, shots, carried, text;
    ItemStyle saved;

    switch (event->kind) {
    case drawItem:
        UseItemStyle(item, &saved);
        TextFace(bold);
        bounds = (**item).bounds;
        if (foodShot == foodBroughtBack) {
            GetIndString(text, huntingStrings, 2);
            NumToString(foodBroughtBack, pounds);
            NumToString(bulletsUsed, shots);
            ReplaceString(huntFirstNameKey, text, pounds);
            ReplaceString(huntFirstValueKey, text, shots);
        } else {
            if (foodBroughtBack == huntCarryLimit)
                GetIndString(text, huntingStrings, 5);
            else
                GetIndString(text, huntingStrings, 6);
            NumToString(foodShot, pounds);
            NumToString(bulletsUsed, shots);
            NumToString(foodBroughtBack, carried);
            ReplaceString(huntPartyKey, text, pounds);
            ReplaceString(huntAmountKey, text, shots);
            ReplaceString(huntUnitKey, text, carried);
        }
        GetIndString(pounds, huntingStrings, 7);
        AppendString(pounds, text);
        TextBox(&text[1], text[0], &bounds, 0);
        UseItemStyle(0, &saved);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Allow a click to dismiss the warning before its five-second timer. */
unsigned long HuntBadWeather(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, huntingStrings, 4);
            ParamText(text, 0, 0, 0);
        } else {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            StartTimer(item, 300);
        }
        return DIALOG_RESOURCE(noticeStyle, noticeDialog);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 0;
}

/* The place list starts at 1 and the starting landmark is -1.
   Add two to show the name of the current stop. */
unsigned long HuntNearTown(ItemHandle item, ItemEvent *event)
{
    Str255 text, place;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, huntingStrings, 1);
            GetIndString(place, 3002, displayGame->landmark + 2);
            ReplaceString(huntReturnKey, text, place);
            ParamText(text, 0, 0, 0);
        } else
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(noticeStyle, noticeDialog);
    case clickItem:
        OpenTrail();
        return 1;
    }
    return 0;
}

/* Use the same five-second timeout as the bad-weather notice. */
unsigned long HuntNoBullets(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, huntingStrings, 3);
            ParamText(text, 0, 0, 0);
        } else {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            StartTimer(item, 300);
        }
        return DIALOG_RESOURCE(noticeStyle, noticeDialog);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 0;
}

/* The startup code calls this entry to load the Main3 segment. */
void LoadMain3Segment(void)
{
}

/* GetMHandle looks up the menu by ID. Item zero controls the whole menu. */
void DisableMenu(short id)
{
    DisableItem(GetMHandle(id), 0);
}

void EnableMenu(short id)
{
    EnableItem(GetMHandle(id), 0);
}

ItemHandle activeDialog;
short activeCancel;
short sessionState;

void AboutDialog(void);
void RestoreJourney(void);
void PressButton(ItemHandle dialog, unsigned short index);
long EditCommand(short command);
void GameMenu(short item);

/* The five MENU resources number their items starting at 1.
   Desk accessories and the system's Edit handler use the Toolbox. */
void ExitGame(void);
void ExportTrailLog(void);
unsigned long SaveAfterTravel(ItemHandle, ItemEvent *);
Boolean RequestQuit(void);
void ManagementMenu(short item);

/* The diskette game unloads the separate About, Game and Management
   segments each time control returns to the main menu handler. */
void ProcessMenu(long choice, short modifiers)
{
#pragma unused(modifiers)
    short menu, item;
    Str255 name;
    Record *party;
    long ticks;

    /* The Menu Manager packs the menu ID above the one-based item number. */
    menu = HiWord(choice);
    item = LoWord(choice);
    switch (menu) {
    case 1000:
        switch (item) {
        case 1:
            AboutDialog();
            UnloadSeg(AboutDialog);
            break;
        default:
            GetItem(GetMHandle(1000), item, name);
            OpenDeskAcc(name);
            break;
        }
        break;
    case 1001:
        switch (item) {
        case 1:
            DisableItem(GetMHandle(1003), 1);
            RestoreJourney();
            break;
        case 2:
            /* During travel, show a notice. SaveAfterTravel returns
               to the trail without writing a file. */
            if (!(displayGame->flags & traveling))
                SaveJourney();
            else
                QueueAction(SaveAfterTravel);
            break;
        case 4:
            ExportTrailLog();
            break;
        case 6:
            ExitGame();
            break;
        case 7:
            party = &displayGame->records[displayGame->slots[localSlot]];
            if (party->wagonFlags & wagonShopping)
                PressButton(activeDialog, (unsigned short)activeCancel);
            Delay(30, &ticks);
            RequestQuit();
            break;
        }
        break;
    case 1002:
        /* Edit commands start at zero. Give the game first chance
           before passing the command to a desk accessory. */
        if (!(Boolean)EditCommand(item - 1))
            SystemEdit(item - 1);
        break;
    case 1003:
        GameMenu(item);
        UnloadSeg(GameMenu);
        break;
    case 1004:
        ManagementMenu(item);
        UnloadSeg(ManagementMenu);
        break;
    }
    HiliteMenu(0);
}

/* The Finder sends four core events to this application. An open
   request supplies a list of documents that the system resolves to FSSpecs. */
short appleEventsAvailable;
FSSpec configPath;
Boolean configCreated;
short configMode;
void SetConfigMode(void);

void CheckAppleError(OSErr result)
{
#pragma unused(result)
}

void ServiceIdle(void);
void LoadConfiguration(void);
pascal OSErr HandleOpenApplication(AppleEvent, AppleEvent, long);
pascal OSErr HandleOpenDocuments(AppleEvent, AppleEvent, long);
pascal OSErr HandlePrintDocuments(AppleEvent, AppleEvent, long);
pascal OSErr HandleQuitApplication(AppleEvent, AppleEvent, long);

/* Install the Finder handlers for launch, open, print and quit. */
void InstallAppleEvents(void)
{
    OSErr error;

    error = AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                                  (EventHandlerProcPtr)HandleOpenApplication, 0, false);
    if (error != noErr)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                                  (EventHandlerProcPtr)HandleOpenDocuments, 0, false);
    if (error != noErr)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,
                                  (EventHandlerProcPtr)HandlePrintDocuments, 0, false);
    if (error != noErr)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                                  (EventHandlerProcPtr)HandleQuitApplication, 0, false);
    if (error != noErr)
        CheckAppleError(error);
}

/* Only pass events to the Apple Event Manager on systems that have it. */
void ProcessAppleEvents(EventRecord event)
{
    OSErr error;

    if (appleEventsAvailable) {
        error = AEProcessAppleEvent(&event);
        if (error != noErr)
            CheckAppleError(error);
    }
}

/* A missing "miss" attribute means the handler read all required
   parameters. A present one means the handler must decline this event. */
OSErr CheckRequiredParameters(AppleEvent event)
{
    OSErr result;
    DescType type;
    Size size;

    result = AEGetAttributePtr(&event, keyMissedKeywordAttr, typeWildCard,
                               &type, 0, 0, &size);
    if (result == errAEDescNotFound)
        return noErr;
    if (!result)
        return errAEEventNotHandled;
    return result;
}

/* MPW's Pascal convention passes a record by address and copies it
   into the callee's frame. All four handlers receive both descriptors.
   The application never writes a response or uses the reference value. */
pascal OSErr HandleOpenApplication(AppleEvent request, AppleEvent response, long refCon)
{
#pragma unused(response, refCon)
    OSErr error;

    error = CheckRequiredParameters(request);
    if (error != noErr)
        return error;
    return noErr;
}

/* The Finder can supply a list of documents. On the first pass
   the game accepts just one file and checks its Finder type. */
pascal OSErr HandleOpenDocuments(AppleEvent request, AppleEvent response, long refCon)
{
#pragma unused(response, refCon)
    FSSpec file;
    AEDescList documents;
    long count, size, i;
    AEKeyword keyword;
    DescType type;
    FInfo info;
    Str255 text;
    OSErr error;

    error = AEGetParamDesc(&request, keyDirectObject, typeAEList, &documents);
    if (error != noErr)
        CheckAppleError(error);
    error = CheckRequiredParameters(request);
    if (error != noErr)
        return error;
    if (!sessionState) {
        error = AECountItems(&documents, &count);
        i = 1;
        while (i <= count) {
            error = AEGetNthPtr(&documents, i, typeFSS, &keyword, &type,
                                (Ptr)&file, sizeof file, &size);
            if (error != noErr)
                CheckAppleError(error);
            error = HGetFInfo(file.vRefNum, file.parID, file.name, &info);
            documentType = info.fdType;
            if (documentType == 'ORCF') {
                /* A configuration supplied by the Finder replaces the temporary
                   default file created during startup. */
                if (configCreated) {
                    HDelete(configPath.vRefNum, configPath.parID,
                            configPath.name);
                    configCreated = false;
                }
                configPath = file;
                configMode = 0;
                LoadConfiguration();
                SetConfigMode();
                break;
            } else if (documentType == 'ORDF')
                break;
            else {
                /* Leave RestoreJourney to the next pass through the event loop. */
                journeyFile = file;
                openSavedJourney = true;
                break;
            }
        }
    } else {
        error = AEInteractWithUser(0x7fffffff, 0, (IdleProcPtr)ServiceIdle);
        GetIndString(text, applicationStrings, 24);
        ShowWarning(text);
    }
    error = AEDisposeDesc(&documents);
    return error;
}

/* This edition answers a Print Documents request with an alert. */
pascal OSErr HandlePrintDocuments(AppleEvent request, AppleEvent response, long refCon)
{
#pragma unused(response, refCon)
    AEDescList documents;
    Str255 text;
    OSErr error;

    error = AEGetParamDesc(&request, keyDirectObject, typeAEList, &documents);
    if (error != noErr)
        CheckAppleError(error);
    error = CheckRequiredParameters(request);
    if (error != noErr)
        return error;
    error = AEInteractWithUser(0x7fffffff, 0, (IdleProcPtr)ServiceIdle);
    GetIndString(text, applicationStrings, 8);
    ShowWarning(text);
    error = AEDisposeDesc(&documents);
    return noErr;
}

/* Close the store first if this wagon is shopping. The normal quit
   path can then ask whether to save the journey. */
pascal OSErr HandleQuitApplication(AppleEvent request, AppleEvent response, long refCon)
{
#pragma unused(response, refCon)
    Record *party;
    OSErr error;

    error = CheckRequiredParameters(request);
    if (error != noErr)
        return error;
    party = &displayGame->records[displayGame->slots[localSlot]];
    if (party->wagonFlags & wagonShopping)
        PressButton(activeDialog, (unsigned short)activeCancel);
    error = RequestQuit();
    return error;
}

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[partySize], unused;
} Crossing;

Crossing raftDamage;
unsigned char sender;
short senderRoute;
ItemStyle welcomeStyle = {6322, bold, srcOr, 14, 0};

void BeginRafting(void);
void SendPartyEvent(unsigned char recipient, short route, unsigned char kind,
                    unsigned char detail, short first, short second);
long SendMessage(unsigned char kind, unsigned char recipient, short route, void *data,
                 short length, Boolean flag);

Boolean raftReported;

/* Send the accumulated losses once. After the last wagon finishes,
   the host broadcasts the arrival and the dialog clears the clip. */
unsigned long RaftLanding(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short waiting;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            if (displayGame->count == 1)
                GetIndString(text, raftingStrings, 1);
            else
                GetIndString(text, raftingStrings, 2);
            ParamText(text, 0, 0, 0);
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 60);
            raftReported = false;
        }
        return DIALOG_RESOURCE(0x030d, 9202);
    case tickItem:
        if (raftReported) {
            /* Once the losses have gone to the host, poll once a second.
               Only the host tells the whole train to leave the river. */
            waiting = CountFlags(displayGame, -1, 0, 1);
            if (!waiting) {
                Handle effect;
                RgnHandle empty;

                UnloadSeg(BeginRafting);
                StopTimer(item);
                if (displayGame->host == sender && displayGame->hostRoute == senderRoute) {
                    SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                    game->flags = finishedRafting;
                }
                effect = GetResource('snd ', 9006);
                if (effect)
                    HUnlock(effect);
                empty = NewRgn();
                SetClip(empty);
                DisposeRgn(empty);
            }
        } else {
            SendMessage(2, displayGame->host, displayGame->hostRoute, &raftDamage, sizeof(raftDamage), true);
            raftReported = true;
        }
        break;
    }
    return 1;
}

/* Trail panels use the displayed and saved models to detect changes.
   The map and the landmark picture occupy the same part of the screen. */
short mapMiles, displayedRations, displayedPace;
short arrivedLandmark = -1;
short displayDepth = 1;
Boolean colorDisplay, displayHasColorQD;
unsigned char articleText[6] = "\pthe ";
unsigned char emptyArticle[2];
/* Entry zero precedes the starting point. Frame 13 is shared by
   several landmarks. The animated and still scenes use the same list. */
short trailSceneFrames[];

enum { wagonPaused = 128 };
void SetButtonIcon(ItemHandle, short, short, Boolean);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
void SetItemAlignment(ItemHandle, short, short);
ItemHandle FindAction(ItemAction action);
void CyclePictureColors(void);
void BeginTalk(void);
void BeginTrade(void);
unsigned long MessageAction(ItemHandle, ItemEvent *);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
unsigned long ShowTrail(ItemHandle, ItemEvent *);
unsigned long ShowStatus(ItemHandle, ItemEvent *);
unsigned long TimeOutAction(ItemHandle, ItemEvent *);
unsigned long ContinueAction(ItemHandle, ItemEvent *);
unsigned long TrailDialog(ItemHandle, ItemEvent *);
unsigned long WagonStatus(ItemHandle, ItemEvent *);
unsigned long ChooseRations(ItemHandle, ItemEvent *);
unsigned long ChoosePace(ItemHandle, ItemEvent *);
unsigned long RestDialog(ItemHandle, ItemEvent *);
unsigned long PacePanel(ItemHandle, ItemEvent *);
unsigned long TrailScene(ItemHandle, ItemEvent *);
unsigned long LandmarkCaption(ItemHandle, ItemEvent *);
unsigned long MapPanel(ItemHandle, ItemEvent *);
unsigned long RationsPanel(ItemHandle, ItemEvent *);

/* The model supplies the distances in miles. Map steps use a
   separate table with the same pair of routes for each leg. */
typedef struct {
    unsigned short direct, alternate;
} LegLength;
LegLength legMiles[], mapSteps[];

/* On legs 8 and 15 a shortcut leaves miles unassigned. The diskette
   returns the incoming D6 word in these cases. The matching step
   count is zero, but the caller still performs the division. */
short MapLegMiles(short leg)
{
    short miles;

    switch (leg) {
    case 7:
        if (displayGame->routeChoice & 1)
            miles = legMiles[leg].alternate;
        else
            miles = legMiles[leg].direct;
        break;
    case 8:
        if (!(displayGame->routeChoice & 1))
            miles = legMiles[leg].direct;
        break;
    case 14:
        if (displayGame->routeChoice & 2)
            miles = legMiles[leg].alternate;
        else
            miles = legMiles[leg].direct;
        break;
    case 15:
        if (!(displayGame->routeChoice & 2))
            miles = legMiles[leg].direct;
        break;
    default:
        miles = legMiles[leg].direct;
        break;
    }
    return miles;
}

/* A bypassed leg contributes no steps. The two paths at each fork
   meet again at the next common landmark. */
short MapLegSteps(short leg)
{
    short steps;

    steps = 0;
    switch (leg) {
    case 7:
        if (displayGame->routeChoice & 1)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].direct;
        break;
    case 8:
        if (!(displayGame->routeChoice & 1))
            steps = mapSteps[leg].direct;
        break;
    case 9:
        if (displayGame->routeChoice & 1)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].direct;
        break;
    case 14:
        if (displayGame->routeChoice & 2)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].direct;
        break;
    case 15:
        if (!(displayGame->routeChoice & 2))
            steps = mapSteps[leg].direct;
        break;
    case 16:
        if (displayGame->routeChoice & 4)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].direct;
        break;
    default:
        steps = mapSteps[leg].direct;
        break;
    }
    return steps;
}

/* The trail is drawn with eight HVof resources. Each pair of signed
   bytes moves a two-pixel square one step from its previous position.
   The alternate counts include the legs on either side of a shortcut. */
typedef struct {
    signed char h, v;
} MapStep;
typedef MapStep **MapPath;

enum {
    firstStretch, greenRiverCutoff, fortBridgerRoute, middleStretch,
    dallesCutoff, fortWallaWallaRoute, finalAlternate, finalNormal
};

MapPath mapPaths[8];

/* Count only the completed legs in the current path. A previous
   landmark in another path means this path starts at step zero. */
short CompletedMapSteps(short leg, short path)
{
    short last, steps, first, i;

    steps = 0;
    first = -1;
    switch (leg) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6:
        if (path == firstStretch)
            first = 0;
        break;
    case 7: case 8: case 9:
        if (path == greenRiverCutoff || path == fortBridgerRoute)
            first = 7;
        break;
    case 10: case 11: case 12: case 13:
        if (path == middleStretch)
            first = 10;
        break;
    case 14: case 15:
        if (path == dallesCutoff || path == fortWallaWallaRoute)
            first = 14;
        break;
    case 16:
        if (path == finalAlternate || path == finalNormal)
            first = 16;
        break;
    }
    last = leg;
    if (first >= 0)
        for (i = first; i <= last; ++i)
            steps += MapLegSteps(i);
    return steps;
}

/* Draw the entire path after its last leg, none before it, and a
   proportional share of the current leg while the party is traveling. */
void MapProgress(short before, short end, short *count, short *length, short path)
{
    short last, miles, remaining, steps;

    last = displayGame->landmark - 1;
    if (last < before) {
        *count = 0;
        *length = -1;
    } else if (last >= end) {
        *count = *length;
    } else {
        if (last >= 0)
            *count = CompletedMapSteps(last, path);
        else
            *count = 0;
        miles = MapLegMiles(last + 1);
        steps = MapLegSteps(last + 1);
        remaining = displayGame->milesLeft;
        *count += (long)(miles - remaining) * steps / miles;
    }
}

/* Each fork has its own pair of resources with common endpoints.
   GetHandleSize returns bytes and each map step occupies two. */
void CountMapSteps(short path, short *count, short *length)
{
    *length = (short)GetHandleSize((Handle)mapPaths[path]) / 2;
    switch (path) {
    case firstStretch:
        MapProgress(-1, 6, count, length, path);
        break;
    case greenRiverCutoff:
        MapProgress(6, 9, count, length, path);
        break;
    case fortBridgerRoute:
        MapProgress(6, 9, count, length, path);
        break;
    case middleStretch:
        MapProgress(9, 13, count, length, path);
        break;
    case dallesCutoff:
        MapProgress(13, 15, count, length, path);
        break;
    case fortWallaWallaRoute:
        MapProgress(13, 15, count, length, path);
        break;
    case finalAlternate:
        MapProgress(15, 16, count, length, path);
        break;
    case finalNormal:
        MapProgress(15, 16, count, length, path);
        break;
    }
}

/* Leave the marker at this path's endpoint for the next path. */
void DrawMapPath(short path, Rect *marker)
{
    short count, length, i;
    MapPath offsets;

    CountMapSteps(path, &count, &length);
    if (count > 0 && count > length)
        count = length;
    if (count > 0) {
        offsets = mapPaths[path];
        for (i = 0; i < count; ++i) {
            OffsetRect(marker, (*offsets)[i].h, (*offsets)[i].v);
            PaintRect(marker);
        }
    }
}

/* The first square marks Independence. Each route bit chooses the
   set of offsets to follow at one of the three forks. */
void DrawMap(void)
{
    Rect square, *marker;
    RGBColor red, foreground;

    if ((unsigned short)displayGame->totalMiles > 0) {
        if (colorDisplay) {
            red.red = 65535;
            red.blue = red.green = 0;
            GetForeColor(&foreground);
            RGBForeColor(&red);
        } else {
            ForeColor(blackColor);
        }
        marker = &square;
        SetRect(marker, 294, 192, 296, 194);
        PaintRect(marker);
        DrawMapPath(firstStretch, marker);
        if (displayGame->routeChoice & 1)
            DrawMapPath(greenRiverCutoff, marker);
        else
            DrawMapPath(fortBridgerRoute, marker);
        DrawMapPath(middleStretch, marker);
        if (displayGame->routeChoice & 2)
            DrawMapPath(dallesCutoff, marker);
        else
            DrawMapPath(fortWallaWallaRoute, marker);
        if (displayGame->routeChoice & 4)
            DrawMapPath(finalAlternate, marker);
        else
            DrawMapPath(finalNormal, marker);
        if (colorDisplay)
            RGBForeColor(&foreground);
    }
}

void OpenMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        mapPaths[path] = (MapPath)GetResource('HVof', 128 + path);
}

void CloseMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        ReleaseResource((Handle)mapPaths[path]);
}

void ClearAppleAction(void)
{
    CloseAction(MessageAction);
}

/* Returning from the crossing must refresh the landmark view even
   though the model may still be at the same landmark. */
void RefreshLandmark(void)
{
    previousLandmark = displayGame->landmark - 1;
}

/* The timer watches the saved mileage. A redraw event always repaints,
   including the first draw after a suspended map becomes visible. */
unsigned long UpdateMap(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            mapMiles = 0;
            StartTimer(item, 15);
            OpenMapPaths();
        }
        break;
    case tickItem:
        if (mapMiles == (unsigned short)savedGame->totalMiles)
            break;
        mapMiles = savedGame->totalMiles;
        if ((**item).suspendCount)
            break;
        /* Fall through to repaint after a change in mileage. */
    case drawItem:
        DrawMap();
        break;
    case closeItem:
        CloseMapPaths();
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Overlay the route on picture 5200 and reopen the trail display
   once per new arrival before the final landmark. */
unsigned long MapPanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5200, 15200, 0, displayDepth, false);
            SetItemHandler(item, 2, UpdateMap, 0);
        }
        return DIALOG_RESOURCE(0x0103, 5200);
    case tickItem:
        if (arrivedLandmark != displayGame->landmark && displayGame->milesLeft == 0
            && displayGame->landmark < 16 && previousLandmark != displayGame->landmark) {
            arrivedLandmark = displayGame->landmark;
            OpenTrail();
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The map and a landmark scene share the middle of the trail screen.
   At a stop, reopening the display can toggle between the two. */
void OpenTrail(void)
{
    if (arrivedLandmark > displayGame->landmark) {
        arrivedLandmark = -1;
        previousLandmark = -2;
    }
    QueueAction(RationsPanel);
    if (displayGame->milesLeft != 0 || displayGame->landmark >= 16
        || previousLandmark == displayGame->landmark) {
        QueueAction(ShowTrail);
        QueueAction(MapPanel);
    } else if ((!FindAction(MapPanel) && !FindAction(TrailScene)) || FindAction(MapPanel)) {
        QueueAction(TrailScene);
        QueueAction(LandmarkCaption);
    } else {
        QueueAction(ShowTrail);
        QueueAction(MapPanel);
    }
    QueueAction(MessageAction);
    QueueAction(ShowStatus);
    if (displayGame->flags & 2)
        QueueAction(TimeOutAction);
    else
        QueueAction(ContinueAction);
    QueueAction(PacePanel);
    ClearDialogKeys();
}

/* The left panel tracks the local wagon's ration icon. The timer
   requests a repaint only after the displayed model changes. */
unsigned long RationsPanel(ItemHandle item, ItemEvent *event)
{
    short rations;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5000, 15000, 0, displayDepth, false);
            displayedRations = displayGame->records[displayGame->slots[localSlot]].rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(0x0101, 5000);
    case tickItem:
        /* Button 5 uses consecutive icon IDs starting at 6030. The
           wagon's ration code is already the offset into that group. */
        rations = displayGame->records[displayGame->slots[localSlot]].rations;
        if (rations != displayedRations) {
            displayedRations = rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, true);
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            OpenTrail();
            break;
        case 3:
            QueueAction(TrailDialog);
            QueueAction(MessageAction);
            break;
        case 4:
            QueueAction(ShowTrail);
            QueueAction(MessageAction);
            QueueAction(WagonStatus);
            break;
        case 5:
            QueueAction(ChooseRations);
            QueueAction(MessageAction);
            break;
        case 6:
            VisitStore();
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

unsigned long LandmarkCaption(ItemHandle item, ItemEvent *event)
{
    Str255 place;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(place, 3002, displayGame->landmark + 2);
            if (displayGame->landmark + 2 == 2 || displayGame->landmark + 2 == 3
                || displayGame->landmark + 2 == 10 || displayGame->landmark + 2 == 13)
                ReplaceString(articleText, place, emptyArticle);
            ParamText(place, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(0x0105, 5400);
    default:
        return 0;
        break;  /* MPW keeps the unreachable success return below. */
    }
    return 1;
}

/* Each picture has two frames. The low bit selects the frame and
   the remaining bits select the monochrome and color resource pair. */
unsigned long TrailScene(ItemHandle item, ItemEvent *event)
{
    short picture, frame;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemHandler(item, 1, DisplayPicture, 0);
            picture = trailSceneFrames[displayGame->landmark + 1];
            frame = picture % 2;
            picture /= 2;
            SetItemPicture(item, 1, 5300 + picture, 15300 + picture,
                           frame, displayDepth, false);
            StartTimer(item, 4);
        }
        return DIALOG_RESOURCE(0x0104, 5300);
    case tickItem:
        if (!(**item).suspendCount && displayHasColorQD) {
            switch (trailSceneFrames[displayGame->landmark + 1]) {
            case 3: case 4: case 5: case 7: case 9:
            case 11: case 12: case 13:
                CyclePictureColors();
            }
        }
        if (displayGame->milesLeft) {
            QueueAction(ShowTrail);
            QueueAction(MapPanel);
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The right panel follows the shared pace. The hunt button checks
   for severe weather before checking whether the party can leave. */
unsigned long PacePanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5800, 15800, 0, displayDepth, false);
            displayedPace = displayGame->pace;
            SetButtonIcon(item, 5, 6050 + displayedPace, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(0x0109, 5800);
    case tickItem:
        /* Another wagon can change the train's pace. Keep button 5
           in step with the model using the icon group starting at 6050. */
        if (displayGame->pace != displayedPace) {
            displayedPace = displayGame->pace;
            SetButtonIcon(item, 5, 6050 + displayedPace, true);
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            BeginTrade();
            QueueAction(MessageAction);
            break;
        case 3:
            BeginTalk();
            QueueAction(MessageAction);
            break;
        case 4:
            QueueAction(RestDialog);
            QueueAction(ShowTrail);
            QueueAction(MessageAction);
            break;
        case 5:
            QueueAction(ChoosePace);
            QueueAction(MessageAction);
            break;
        case 6:
            if (displayGame->weather >= 7)
                QueueAction(HuntBadWeather);
            else if (!CountFlags(displayGame, -1, wagonPaused, 0))
                HuntRequest();
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* Eighteen stops give seventeen legs. Both tables occupy the space
   for eighteen pairs before the next table in the A5 image. The final
   pair stays zero and the route calculations stop at index 16. */
enum { trailStopCount = 18 };
LegLength mapSteps[trailStopCount] = {
    {4, 0}, {12, 0}, {7, 0}, {22, 0}, {6, 0}, {15, 0},
    {6, 0}, {8, 3}, {4, 0}, {7, 8}, {4, 0}, {14, 0},
    {8, 0}, {11, 0}, {8, 12}, {7, 0}, {10, 7}
};

short trailSceneFrames[trailStopCount] = {
    0, 13, 13, 1, 2, 3, 4, 5, 6, 13, 7, 8, 13, 9, 10, 11, 12, 14
};
