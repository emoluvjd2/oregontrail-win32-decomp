/* Application startup on the Macintosh diskette edition. The application
   carries the monochrome images. Color QuickDraw can also use the Imag
   resources in a separate Oregon Color file. */
#include <AppleTalk.h>
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <OSEvents.h>
#include <TextEdit.h>
#include <Files.h>
#include <Fonts.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>
#include <GestaltEqu.h>
#include <Traps.h>
#include <Scrap.h>
#include <Sound.h>
#include <Retrace.h>
#include "wagon.h"

#pragma segment Init

enum { applicationStrings = 3000, configFileName = 5, colorFile = 6,
       colorInFolder = 7, cannotPrint = 8, applicationName = 10,
       newerConfig = 11, invalidConfig = 12 };
enum { configVersion = 1, configPacketBytes = 578, startupEffect = 9007 };
enum { resourceMissing = 1, resourceChanged = 2 };
enum { minimumSystem = 0x0602, firstGestaltSystem = 0x0605 };
enum { modelInterval = 75, packetInterval = 10, gameSocket = 66 };
enum { modelPacket = 1, commandPacket = 2, eventPacket = 7 };
enum { journalBytes = 10240, cacheEntries = 18, indexBytes = 2100, extraBytes = 16 };
enum { packetCount = 16, maxPayload = 570, maxPlayers = 32, eventCount = 8 };

/* Config owns the settings and score file format. */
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

typedef struct {
    Str27 name;
    long points;
} ScoreEntry;

typedef struct {
    short count, capacity, unknown4;
    ScoreEntry entries[10];
} ScoreList;

typedef struct {
    OSType signature;
    short version;
    Str31 title;
    ConfigSettings settings;
    ScoreList scores[2];
} Configuration;

typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[supplyCount];
    Str15 gameName;
    Str15 names[5];
} LobbyMessage;

typedef struct {
    short entryIndex;
    short firstLine;
    char *data;
    Str255 text;
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

typedef struct {
    char *firstMessage, *endMessages;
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
    char *start, *next, *limit;
    short dropped;
} JournalQueue;

/* Each vertical retrace callback finds the application's A5 in the
   long word immediately preceding its VBL task. */
typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

/* Event parameters travel as two signed words after the event type and detail. */
typedef struct {
    unsigned char kind, detail;
    short first, second;
} PartyEvent;

/* The local packet includes a 78-byte MPP block. Its DDP write
   descriptor points at the storage preceding the wire header. */
typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    short route;
    long retryAt;
    unsigned char retryCount, recipients;
    unsigned char acknowledged[maxPlayers];
    MPPParamBlock request;
    unsigned char frame[36];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
    char payload[maxPayload];
} Packet;

typedef struct {
    ResType type;
    short count;
} ResourceCount;

typedef struct {
    short id;
    long size;
    short checksum;
} CodeEntry;

SysEnvRec systemInfo;
Boolean hasColorFile, displayHasColorQD, openSavedJourney;
short appleEventsAvailable;
OSType documentType;
FSSpec configPath, journeyFile;
GrafPtr trailPort, priorTrailPort;
Handle memoryReserve;
SndChannelPtr soundChannel;

ConfigSettings settings;
Configuration *config;
Ptr configPacket;
EntityName *serviceName;
short demonstration;
long powerManager, cpuIdle, serialPower;
short configMode;

Model *game, *savedGame, *displayGame, *incomingGame;
LobbyMessage lobby;
PartyEvent *pendingEvents;
short pendingCount;
ModelClock *modelClock, *packetClock;
Packet *outbox;
unsigned char sender;
short senderRoute;
Boolean deliveryActive;

JournalState journalState;
JournalQueue *activeJournal, secondQueue, firstQueue;
Message *visibleEntries;
char *journalData;
short *recordOffsets, *lineOffsets;

void ReportError(short code, const unsigned char *routine);
void ShowWarning(Str255 text);
void PlayEffect(short id);
void LoadControlImages(void);
void PrepareDisplay(void);
void InitializeDisplay(GrafPtr window, Boolean color, Boolean center);
void Personalize(void);
void AboutDialog(void);
pascal long ReleaseReserve(Size requested);

void ConfigFailure(short message);
void LoadConfiguration(void);
void SetConfigMode(void);
void ClearJournal(void);
void StopPackets(void);
void PktAddFilter(unsigned char kind, void (*receive)(Ptr));
void ReceiveEvent(Ptr bytes);
void ReceiveCommand(Ptr bytes);
void ReceiveModel(Ptr bytes);
pascal void ModelRetrace(void);
pascal void PacketRetrace(void);

void MECCStartUp(void);
void ModelInit(void);
short PktInit(void);
Boolean TrapAvailable(short number);
short CheckStartupResources(void);
short ReportStartupError(short error);

/* MPW defers address calculations for these Pascal strings until the
   point of use. The definitions at the end supply the array bounds. */
unsigned char configInitFirst[];
unsigned char configInitSecond[];
unsigned char configInitThird[];
unsigned char newMenuBarError[];
unsigned char initError[];
unsigned char allocateWindowError[];
unsigned char getWindowError[];
unsigned char startupFirst[];
unsigned char heapSizeError[];
unsigned char memorySizeError[];
unsigned char startupSecond[];
unsigned char startupThird[];
unsigned char firstQueueError[];
unsigned char secondQueueError[];
unsigned char dataError[];
unsigned char offsetError[];
unsigned char lineError[];
unsigned char cacheError[];
unsigned char modelInitFirst[];
unsigned char modelInitSecond[];
unsigned char modelInitThird[];
unsigned char modelInitFourth[];
unsigned char packetInitFirst[];
unsigned char packetInitFourth[];
unsigned char packetInitFifth[];

/* Try the game directory first. The second string gives the path
   through the Oregon Trail Color folder or volume.
   Leave the file open so Display can find its Imag resources. */
void OpenColorFile(void)
{
    Str255 name;
    short file;

    hasColorFile = false;
    if (systemInfo.hasColorQD) {
        GetIndString(name, applicationStrings, colorFile);
        file = OpenRFPerm(name, 0, fsRdPerm);
        if (file == -1) {
            GetIndString(name, applicationStrings, colorInFolder);
            file = OpenResFile(name);
        }
        hasColorFile = file != -1;
    }
}

/* Bit 11 in a Macintosh trap word selects the Toolbox trap table. */
TrapType TrapTypeFor(short trap)
{
    if (trap & 0x0800)
        return ToolTrap;
    return OSTrap;
}

/* The caller reads entry->count and handles CODE resources separately.
   Return the next table entry. The caller stops if the error flag is set. */
ResourceCount *CheckResourceCount(ResourceCount *entry, short expected, short *error)
{
    if (Count1Resources(entry->type) != expected)
        *error = resourceChanged;
    return ++entry;
}

/* The Resource Manager's "1" calls search only the current resource file.
   Resource type indices start at one. */
short CountFileResources(void)
{
    ResType type;
    short index;
    short total = 0;

    for (index = Count1Types(); index > 0; index--) {
        Get1IndType(&type, index);
        total += Count1Resources(type);
    }
    return total;
}

/* Read a resident resource as unsigned bytes. The sum wraps at 16 bits. */
short CodeChecksum(Handle code)
{
    unsigned short sum = 0;
    Size size;
    unsigned char *end;
    unsigned char *p;

    size = GetHandleSize(code);
    end = (unsigned char *)*code + size;
    for (p = (unsigned char *)*code; p < end; ++p)
        sum += *p;
    return sum;
}

/* Look up each resource without loading it. Check the sum only for
   resident code. Allow a four-byte difference from MaxSizeRsrc.
   Return the next table entry, including after a failed lookup. */
CodeEntry *CheckCodeResources(CodeEntry *entry, short count, short *error)
{
    short difference;
    short i;
    Handle code;

    if (Count1Resources('CODE') != count)
        *error = resourceChanged;
    else {
        for (i = 0; i < count && !*error; i++, entry++) {
            SetResLoad(false);
            code = Get1Resource('CODE', entry->id);
            SetResLoad(true);
            if (!code)
                *error = resourceMissing;
            else {
                if ((difference = entry->size - MaxSizeRsrc(code)) > 4 || difference < -4)
                    *error = resourceChanged;
                else if (*code && CodeChecksum(code) != entry->checksum)
                    *error = resourceChanged;
            }
            if (code && !*code)
                ReleaseResource(code);
        }
    }
    return entry;
}

/* Allocations include sixteen spare bytes beyond the usable capacity.
   Each queue feeds the same journal. The byte and line indices let the
   display find a message without scanning the journal from the start. */
void InitMessagePanel(void)
{
    enum { primaryBytes = 1024, secondaryBytes = 256 };

    firstQueue.start = (char *)NewPtr(primaryBytes + extraBytes);
    if (!firstQueue.start)
        ReportError(1, firstQueueError);
    firstQueue.limit = &firstQueue.start[primaryBytes];
    secondQueue.start = (char *)NewPtr(secondaryBytes + extraBytes);
    if (!secondQueue.start)
        ReportError(2, secondQueueError);
    secondQueue.limit = &secondQueue.start[secondaryBytes];
    activeJournal = &firstQueue;
    journalData = journalState.firstMessage = (char *)NewPtr(journalBytes + extraBytes);
    if (!journalState.firstMessage)
        ReportError(3, dataError);
    recordOffsets = journalState.entryOffsets = (short *)NewPtr(indexBytes + extraBytes);
    if (!journalState.entryOffsets)
        ReportError(4, offsetError);
    lineOffsets = journalState.entryLines = (short *)NewPtr(indexBytes + extraBytes);
    if (!journalState.entryLines)
        ReportError(5, lineError);
    visibleEntries = (Message *)NewPtr(cacheEntries * sizeof(Message) + extraBytes);
    if (!visibleEntries)
        ReportError(6, cacheError);
    ClearJournal();
}

/* Initialize QuickDraw before the window and dialog managers.
   MoreMasters adds space in the application heap for the handles
   that the game and the Resource Manager will allocate. */
void InitializeToolbox(void)
{
    short i;

    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(0);
    FlushEvents(everyEvent, 0);
    MaxApplZone();
    for (i = 0; i < 25; ++i)
        MoreMasters();
}

/* Install the application's menu bar, then add the desk accessories
   from the system's DRVR resources to the Apple menu. */
void InstallMenus(void)
{
    Handle bar;

    bar = GetNewMBar(1000);
    if (!bar)
        ReportError(ResError(), newMenuBarError);
    SetMenuBar(bar);
    DisposHandle(bar);
    AddResMenu(GetMHandle(1000), 'DRVR');
    DrawMenuBar();
}

/* The three working models have space for one extra wagon each.
   The incoming AppleTalk snapshot in ModelInit has no extra record. */
void AllocateModels(void)
{
    game = (Model *)NewPtr(sizeof(Model) + sizeof(Record));
    displayGame = (Model *)NewPtr(sizeof(Model) + sizeof(Record));
    savedGame = (Model *)NewPtr(sizeof(Model) + sizeof(Record));
    if (!game || !displayGame || !savedGame)
        ReportError(MemError(), initError);
    lobby.status = 0;
    ModelInit();
    LoadControlImages();
}

/* Both paths open window resource 1000 in caller-owned storage.
   The machine's QuickDraw support selects the window type. The
   separate color file determines whether color artwork is available. */
void AllocateWindow(void)
{
    trailPort = (GrafPtr)NewPtr(sizeof(WindowRecord));
    if (!trailPort)
        ReportError(MemError(), allocateWindowError);
    if (displayHasColorQD)
        trailPort = GetNewCWindow(1000, (Ptr)trailPort, (WindowPtr)-1);
    else
        trailPort = GetNewWindow(1000, (Ptr)trailPort, (WindowPtr)-1);
    if (!trailPort)
        ReportError(ResError(), getWindowError);
    GetPort(&priorTrailPort);
    SetPort(trailPort);
    TextFont(6322);
    TextSize(14);
    TextFace(bold);
    InitializeDisplay(trailPort, hasColorFile, true);
}

void StartPackets(void)
{
    if (PktInit() != noErr) {
        StopPackets();
        ExitToShell();
    }
}

Boolean HasGestalt(void)
{
    if (systemInfo.systemVersion < firstGestaltSystem)
        return false;
    return TrapAvailable(_Gestalt);
}

Boolean TrapAvailable(short number)
{
    TrapType type;
    short size;

    type = TrapTypeFor(number);
    if (type == ToolTrap) {
        number &= 0x7ff;
        /* A 512-entry table maps the slot 512 past InitGraf back to
           InitGraf itself. Larger tables distinguish the two slots. */
        if (NGetTrapAddress(_InitGraf, type) == NGetTrapAddress(_InitGraf + 0x200, ToolTrap))
            size = 0x200;
        else
            size = 0x400;
        if (number >= size)
            number = _Unimplemented;
    }
    return NGetTrapAddress(number, type) != NGetTrapAddress(_Unimplemented, ToolTrap);
}

/* Keep incoming snapshots separate from the live model. Install
   the model, command and event handlers before starting the model
   clock on the vertical retrace queue. */
void ModelInit(void)
{
    short i;
    OSErr error;

    savedGame->flags = 0;
    displayGame->flags = 0;
    game->flags = 0;
    pendingEvents = (PartyEvent *)NewPtr(sizeof(PartyEvent) * eventCount);
    if (!pendingEvents)
        ReportError(MemError(), modelInitFourth);
    pendingCount = 0;
    for (i = 0; i < eventCount; ++i)
        pendingEvents[i].kind = 0;
    incomingGame = (Model *)NewPtr(sizeof(Model));
    if (!incomingGame)
        ReportError(MemError(), modelInitThird);
    PktAddFilter(modelPacket, ReceiveModel);
    PktAddFilter(commandPacket, ReceiveCommand);
    PktAddFilter(eventPacket, ReceiveEvent);
    modelClock = (ModelClock *)NewPtrSys(sizeof(ModelClock));
    if (!modelClock)
        ReportError(MemError(), modelInitFirst);
    modelClock->savedA5 = SetCurrentA5();
    modelClock->task.qType = vType;
    modelClock->task.vblAddr = ModelRetrace;
    modelClock->task.vblCount = modelInterval;
    modelClock->task.vblPhase = 0;
    error = VInstall((QElemPtr)&modelClock->task);
    if (error)
        ReportError(error, modelInitSecond);
}

/* Prepare each AppleTalk send request once. Its write descriptor
   points into the same packet, so the outbox stays at a fixed address
   while the retrace task handles delivery. */
short PktInit(void)
{
    Packet *packet;
    short i;
    OSErr error;

    /* The game allocates one spare slot beyond the 16 DDP requests
       it sets up for transmission here. */
    outbox = (Packet *)NewPtr(sizeof(Packet) * (packetCount + 1));
    if (!outbox)
        ReportError(MemError(), packetInitFirst);
    packet = outbox;
    for (i = 0; i < packetCount; ++i, ++packet) {
        packet->status = 0;
        packet->busy = 0;
        packet->request.DDP.ioCompletion = 0;
        packet->request.DDP.socket = gameSocket;
        packet->request.DDP.checksumFlag = 1;
        packet->request.DDP.DDPptrs.wdsPointer = (Ptr)&packet->frame;
    }
    packetClock = (ModelClock *)NewPtrSys(sizeof(ModelClock));
    if (!packetClock)
        ReportError(MemError(), packetInitFourth);
    packetClock->savedA5 = SetCurrentA5();
    packetClock->task.qType = vType;
    packetClock->task.vblAddr = PacketRetrace;
    packetClock->task.vblCount = packetInterval;
    packetClock->task.vblPhase = 0;
    error = VInstall((QElemPtr)&packetClock->task);
    if (error)
        ReportError(error, packetInitFifth);
    sender = '*';
    senderRoute = 1;
    deliveryActive = true;
    return error;
}

void InitSound(void)
{
    soundChannel = (SndChannelPtr)NewPtrClear(sizeof(SndChannel));
    if (soundChannel) {
        soundChannel->userInfo = 0;
        soundChannel->qLength = stdQLength;
    }
    PlayEffect(startupEffect);
}

/* All failed resource checks share one warning. Restore the arrow
   cursor before showing it and return the specific error to the caller. */
short ReportStartupError(short error)
{
    Str255 text;

    if (error != noErr) {
        InitCursor();
        GetIndString(text, 2002, 1);
        ShowWarning(text);
    }
    return error;
}

/* Check the signature and supported version before matching the
   application title. The comparison includes the Pascal length byte. */
Boolean CheckConfiguration(void)
{
    Str255 text;
    short i;

    if (config->signature == 'MECC' && config->version <= configVersion) {
        GetIndString(text, applicationStrings, applicationName);
        for (i = 0; i <= text[0]; i++)
            if (text[i] != config->title[i])
                return false;
        return true;
    }
    return false;
}

/* Start in local mode to read this Mac's preferences before using
   them to choose a network role. A newer file version has a separate
   warning from an unrecognized signature or application name. */
void ConfigInit(void)
{
    config = (Configuration *)NewPtr(sizeof(Configuration));
    if (!config)
        ReportError(MemError(), configInitFirst);
    configPacket = NewPtr(configPacketBytes);
    if (!configPacket)
        ReportError(MemError(), configInitSecond);
    serviceName = (EntityName *)NewPtr(sizeof(EntityName));
    if (!serviceName)
        ReportError(MemError(), configInitThird);
    settings.network = 0;
    configMode = 0;
    LoadConfiguration();
    if (!demonstration && !CheckConfiguration()) {
        if (config->version > configVersion)
            ConfigFailure(newerConfig);
        else
            ConfigFailure(invalidConfig);
    }
    SetConfigMode();
}

/* On systems without Apple events, read Finder launch documents here.
   A configuration overrides the default pathname. A saved journey is
   recorded for Main to open once startup has finished. */
void OpenStartupFiles(void)
{
    long process;
    short count;
    AppFile file;
    short action;
    Str255 message, volumeName;
    short i;
    OSErr error;

    HGetVol(volumeName, &configPath.vRefNum, &configPath.parID);
    GetIndString(configPath.name, applicationStrings, configFileName);
    if (!appleEventsAvailable) {
        CountAppFiles(&action, &count);
        if (action == appPrint) {
            GetIndString(message, applicationStrings, cannotPrint);
            ShowWarning(message);
            ExitToShell();
        }
        openSavedJourney = false;
        for (i = 1; i <= count; i++) {
            GetAppFiles(i, &file);
            ClrAppFiles(i);
            if (file.fType == 'ORCF') {
                error = GetWDInfo(file.vRefNum, &configPath.vRefNum,
                    &configPath.parID, &process);
                BlockMove(file.fName, configPath.name, file.fName[0] + 1);
                break;
            }
            if (file.fType == 'WWDC' || file.fType == 'ORDC') {
                ClrAppFiles(i);
                error = GetWDInfo(file.vRefNum, &journeyFile.vRefNum,
                    &journeyFile.parID, &process);
                BlockMove(file.fName, journeyFile.name, file.fName[0] + 1);
                documentType = file.fType;
                openSavedJourney = true;
                break;
            }
        }
    }
}

/* The shipped MECC 3 resource is present but empty, so validation
   ends at the size check. A populated table would give a total count,
   counts by type and one size and checksum per CODE segment. */
short CheckStartupResources(void)
{
    Ptr end;
    Handle list;
    short expected;
    short error = 0;
    ResourceCount *entry;
    ResType type;
    short count;

    list = Get1Resource('MECC', 3);
    if (!list)
        return resourceMissing;
    if (!SizeResource(list)) {
        ReleaseResource(list);
        return 0;
    }
    expected = **(short **)list;
    if ((count = CountFileResources()) < expected)
        error = resourceMissing;
    else if (count > expected)
        error = resourceChanged;
    MoveHHi(list);
    HLock(list);
    end = *list + GetHandleSize(list);
    entry = (ResourceCount *)(*list + 2);
    while (!error && (Ptr)entry < end) {
        type = entry->type;
        count = entry->count;
        if (type == 'CODE')
            entry = (ResourceCount *)CheckCodeResources((CodeEntry *)&entry[1], count, &error);
        else
            entry = CheckResourceCount(entry, count, &error);
    }
    HUnlock(list);
    return error;
}

/* Establish system capabilities before opening the color resources.
   Finder launch files can select a different configuration, so read
   them before ConfigInit. The clock seeds QuickDraw's random sequence. */
void InitializeApplication(void)
{
    unsigned long seed;

    InitializeToolbox();
    MPPOpen();
    InitCursor();
    UnloadScrap();
    MECCStartUp();
    StartPackets();
    OpenColorFile();
    PrepareDisplay();
    InitMessagePanel();
    AllocateWindow();
    OpenStartupFiles();
    ConfigInit();
    InstallMenus();
    GetDateTime(&seed);
    qd.randSeed = seed;
    InitSound();
    AllocateModels();
}

/* SysEnvRec also supplies the data shown in the system information panel. */
void MECCStartUp(void)
{
    enum { minimumHeap = 300L * 1024, reserveSize = 20L * 1024 };
    long contiguous;
    Handle preload;
    Handle firstResource, thirdResource;
    long available;
    long response;
    Handle secondResource;
    Str255 text;
    long result;
    short problem;

    /* Keep the alert templates in memory before testing free space. */
    preload = GetResource('ALRT', 1000);
    preload = GetResource('DITL', 1000);
    preload = GetResource('STR#', 1000);
    preload = GetResource('ALRT', 2003);
    preload = GetResource('DITL', 2003);
    firstResource = GetResource('STR#', 1000);
    secondResource = GetResource('STR#', 1001);
    if (!firstResource || !secondResource)
        ReportError(ResError(), startupFirst);
    HNoPurge(firstResource);
    HNoPurge(secondResource);

    firstResource = GetResource('MECC', 0);
    secondResource = GetResource('MECC', 2);
    thirdResource = GetResource('MECC', 4);
    if (!firstResource || !secondResource || !thirdResource)
        ReportError(ResError(), startupSecond);
    HNoPurge(firstResource);
    HNoPurge(secondResource);
    HNoPurge(thirdResource);
    Personalize();
    UnloadSeg((Ptr)AboutDialog);

    if ((unsigned long)(ApplicationZone()->bkLim - (Ptr)ApplicationZone()) < minimumHeap)
        ReportError(memFullErr, heapSizeError);
    PurgeSpace(&available, &contiguous);
    if (available < minimumHeap)
        ReportError(memFullErr, memorySizeError);
    /* The grow-zone callback releases this handle when memory is low. */
    memoryReserve = NewHandle(reserveSize);
    if (!memoryReserve)
        ReportError(memFullErr, startupThird);
    SetGrowZone(ReleaseReserve);

    /* SysEnvirons fills the initial record. Where Gestalt is available,
       the game refreshes individual fields and still accepts System 6.0.2. */
    SysEnvirons(1, &systemInfo);
    if (!HasGestalt()) {
        if (systemInfo.systemVersion < minimumSystem) {
            GetIndString(text, 1001, 4);
            ShowWarning(text);
            ExitToShell();
        }
    } else {
        result = Gestalt(gestaltAppleEventsAttr, &response);
        appleEventsAvailable = response & (1 << gestaltAppleEventsPresent);
        result = Gestalt(gestaltMachineType, &response);
        systemInfo.machineType = response - 2;
        result = Gestalt(gestaltProcessorType, &response);
        systemInfo.processor = response;
        result = Gestalt(gestaltSystemVersion, &response);
        systemInfo.systemVersion = response;
        result = Gestalt(gestaltAppleTalkVersion, &response);
        systemInfo.atDrvrVersNum = response;
        result = Gestalt(gestaltQuickdrawVersion, &response);
        systemInfo.hasColorQD = response >= gestalt8BitQD;
        if (systemInfo.systemVersion < minimumSystem) {
            GetIndString(text, 1001, 4);
            ShowWarning(text);
            ExitToShell();
        }
        result = Gestalt(gestaltPowerMgrAttr, &response);
        if (!result) {
            powerManager = response & (1 << gestaltPMgrExists);
            if (powerManager) {
                cpuIdle = response & (1 << gestaltPMgrCPUIdle);
                serialPower = response & (1 << gestaltPMgrSCC);
            }
        }
    }
    if (systemInfo.machineType < 0) {
        GetIndString(text, 1001, 5);
        ShowWarning(text);
        ExitToShell();
    }
    if ((problem = CheckStartupResources()) != noErr) {
        ReportStartupError(problem);
        ExitToShell();
    }
}

unsigned char configInitFirst[12] = "\pConfInit1";
unsigned char configInitSecond[12] = "\pConfInit2";
unsigned char configInitThird[12] = "\pConfInit3";
unsigned char newMenuBarError[12] = "\pGetNewMBar";
unsigned char initError[8] = "\pInit1";
unsigned char allocateWindowError[16] = "\pAllocateWindow";
unsigned char getWindowError[14] = "\pGetNewWindow";
unsigned char startupFirst[14] = "\pMECCStartUp1";
unsigned char startupSecond[14] = "\pMECCStartUp2";
unsigned char heapSizeError[10] = "\pHeapSize";
unsigned char memorySizeError[10] = "\pMemSize";
unsigned char startupThird[14] = "\pMECCStartUp3";
unsigned char firstQueueError[18] = "\pInitMessagePanel";
unsigned char secondQueueError[18] = "\pInitMessagePanel";
unsigned char dataError[18] = "\pInitMessagePanel";
unsigned char offsetError[18] = "\pInitMessagePanel";
unsigned char lineError[18] = "\pInitMessagePanel";
unsigned char cacheError[18] = "\pInitMessagePanel";
unsigned char modelInitFirst[12] = "\pModelInit1";
unsigned char modelInitSecond[12] = "\pModelInit2";
unsigned char modelInitThird[12] = "\pModelInit3";
unsigned char modelInitFourth[12] = "\pModelInit4";
unsigned char packetInitFirst[10] = "\pPktInit1";
unsigned char packetInitFourth[10] = "\pPktInit4";
unsigned char packetInitFifth[10] = "\pPktInit5";
