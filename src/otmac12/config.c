/* The Oregon Config file and the AppleTalk List of Legends service.
   In single-user mode the file is authoritative. On a network the
   leader holds an in-memory copy and Main writes changes after a delay.
   Both transports use the Macintosh record layouts below. */
#include <AppleTalk.h>
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <Files.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>

#pragma segment Config

enum { singleUser, networkUser, networkLeader };
enum {
    stopService = 1, requestLock, getSettings, getLegends,
    putSettings, putLegends, releaseLock
};
enum { applicationStrings = 3000, leaderName = 9, applicationName = 10,
       invalidFile = 12, noAppleTalk = 13, noLeader = 14,
       oldAppleTalk = 15, writeProtectedMessage = 17 };
enum { networkMenu = 1004, firstModeTitle = 4, networkMenuItem = 6 };
enum { defaultConfig = 1000, closingDialog = 2030, leaderFoundDialog = 2061 };
enum { maximumAttempts = 20, ticksPerSecond = 60, retryTicks = 30,
       lockTicks = 5 * ticksPerSecond, saveDelay = 15 * ticksPerSecond };
enum { leaderDriverVersion = 48, leaderAlreadyExists = 1 };
enum { lookupInterval = 2, lookupRetries = 4, nameHeaderBytes = 9,
       nameLengthBytes = 3, packetBytes = 578, scoreHeaderBytes = 2 };

/* The 418-byte preferences record is also copied to the local settings.
   The option numbers identify their destinations in the game model.
   Bytes with no established meaning keep their offsets in this record. */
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

/* Each table holds ten Pascal names and scores. The third word in the
   header is copied with the table, but Config never interprets it. */
typedef struct {
    Str27 name;
    long points;
} ScoreEntry;

typedef struct {
    short count, capacity, unknown4;
    ScoreEntry entries[10];
} ScoreList;

/* Volume, directory and name have the same layout as a System 7 FSSpec.
   The earlier File Manager header has no declaration for it. */
typedef struct {
    short vRefNum;
    long parID;
    Str63 name;
} ConfigPath;

typedef struct {
    OSType signature;
    short version;
    Str31 title;
    ConfigSettings settings;
    ScoreList scores[2];
} Configuration;

enum { configBytes = sizeof(Configuration) };

ConfigSettings settings;
SysEnvRec systemInfo;
unsigned long configTick;
Boolean configPending;
short demonstration;
Boolean configReady, configCreated;

/* The close error is defined at the end of this file. As in Export,
   an open bound lets MPW defer its address calculation until needed. */
unsigned char configCloseError[];
unsigned char configCreateError[14] = "\pConfCreate1";
unsigned char configDelayError[14] = "\pMasterDelay";
unsigned char configOpenMasterError[12] = "\pOpenMaster";
unsigned long configLockTick;
Boolean configLocked;
BDSElement configReply;
AddrBlock serviceAddress;
Boolean serviceFound;
EntityName *serviceName;
Ptr registeredName;
Ptr configPacket;
/* Main's completion routine reads A5 from the long immediately
   preceding the incoming ATP parameter block. */
long configA5;
ATPParamBlock configRequest;
MPPParamBlock configName;
ATPParamBlock configResponse;
Str32 networkZone = "\p*";
Str32 networkObject = "\p=";
/* Save the original self-send state so CloseConfig can restore it. */
char selfSendEnabled = 1;
unsigned long configModified;
short configFile = -1;
Configuration *config;
ConfigPath configPath;
short configMode;

void ResetConfig(void);
Boolean FindService(void);
void CenterDialog(DialogPtr dialog);
DialogPtr OpenDialog(short id);
short GameRandom(short limit);
void ReportError(short code, const unsigned char *routine);
void ShowWarning(Str255 text);
void ReportFileError(short code, Boolean fatal);
void ConfigCompletion(void);
void CloseConfigFile(void);
void CreateConfig(void);
void LockConfigFile(void);
void OpenConfigFile(void);
void ReadConfigFile(void);
void UnlockConfigFile(void);
Boolean CheckConfigFile(void);
void WriteConfigFile(void);
void CloseMaster(Boolean async);
short OpenConfigNetwork(void);
void MasterDelay(void);
void OpenMaster(void);
Boolean SendConfigRequest(short command, Ptr data, short length);
void SendConfigReply(Ptr data, short length);
void ListenForConfig(void);
void ConfigFailure(short message);
void StoreSettings(void);
void ApplySettings(void);
void UpdateNetworkMenu(void);
void ConfigWriteError(short error);

/* Calling this empty entry brings the segment into memory. */
void LoadConfigSegment(void)
{
}

/* The demonstration never takes a lock. Otherwise the open file
   number tells us whether to release a disk range or a network lock. */
void UnlockScores(void)
{
    if (demonstration)
        return;
    if ((configMode == networkUser || configMode == networkLeader) && configFile == -1)
        SendConfigRequest(releaseLock, 0, 0);
    else {
        UnlockConfigFile();
        CloseConfigFile();
    }
}

/* A network score packet reserves two bytes for the category. Only
   the first byte is used. The two tables contain the individual
   and wagon train rankings. */
void LoadScores(short category, ScoreList *list)
{
    Boolean changed;

    if (configMode == networkUser || configMode == networkLeader) {
        *configPacket = category;
        if (SendConfigRequest(getLegends, configPacket, scoreHeaderBytes))
            config->scores[category] = *(ScoreList *)configPacket;
        *list = config->scores[category];
    } else {
        changed = CheckConfigFile();
        if (changed) {
            OpenConfigFile();
            LockConfigFile();
            ReadConfigFile();
        }
        *list = config->scores[category];
        if (changed) {
            UnlockConfigFile();
            CloseConfigFile();
        }
    }
}

/* The network setting belongs to this Mac. Only the other preferences
   are replaced from the leader's copy. */
void LoadConfiguration(void)
{
    Boolean changed;
    short mode;

    if (configMode == networkUser || configMode == networkLeader) {
        if (SendConfigRequest(getSettings, 0, 0)) {
            mode = config->settings.network;
            config->settings = *(ConfigSettings *)configPacket;
            config->settings.network = mode;
        }
        ApplySettings();
    } else {
        changed = CheckConfigFile();
        if (changed) {
            OpenConfigFile();
            LockConfigFile();
            ReadConfigFile();
        }
        ApplySettings();
        if (changed) {
            UnlockConfigFile();
            CloseConfigFile();
        }
    }
}

/* A failed AppleTalk setup leaves this Mac in client mode.
   Only a successful setup may start the score service. */
void SetConfigMode(void)
{
    short error;

    if (configMode != networkLeader)
        CloseMaster(false);
    configMode = settings.network;
    if (configMode != singleUser) {
        error = OpenConfigNetwork();
        if (error != noErr)
            configMode = networkUser;
    }
    if (configMode == networkLeader && !error)
        OpenMaster();
    UpdateNetworkMenu();
}

/* A successful network lock leaves configFile at -1. If the master
   does not answer, lock the on-disk record for the caller instead. */
void LockScores(void)
{
    if (demonstration)
        return;
    if ((configMode == networkUser || configMode == networkLeader) &&
        SendConfigRequest(requestLock, 0, 0))
        return;
    if (configPending)
        ResetConfig();
    CheckConfigFile();
    OpenConfigFile();
    LockConfigFile();
    ReadConfigFile();
}

void RefreshScores(short category, ScoreList *list)
{
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
        *configPacket = category;
        if (SendConfigRequest(getLegends, configPacket, scoreHeaderBytes))
            config->scores[category] = *(ScoreList *)configPacket;
    }
    *list = config->scores[category];
}

/* Refresh the shared preferences under the caller's lock. Keep
   this Mac's network role when applying the leader's settings. */
void RefreshConfiguration(void)
{
    short mode;

    if (demonstration)
        return;
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
        if (SendConfigRequest(getSettings, 0, 0)) {
            mode = config->settings.network;
            config->settings = *(ConfigSettings *)configPacket;
            config->settings.network = mode;
        }
    }
    ApplySettings();
}

/* A leader must finish pending writes before releasing the shared
   buffers. Undo self-send only if we enabled it on this Mac. */
void CloseConfig(void)
{
    if (configMode == networkLeader) {
        MasterDelay();
        CloseMaster(false);
        ResetConfig();
    }
    if (config)
        DisposPtr((Ptr)config);
    if (serviceName) {
        DisposPtr((Ptr)serviceName);
        serviceFound = false;
    }
    if (configPacket)
        DisposPtr(configPacket);
    if (!selfSendEnabled) {
        configName.SETSELF.newSelfFlag = selfSendEnabled;
        PSetSelfSend(&configName, false);
    }
}

/* Update the local copy first. A network update sends just one
   score table with its category in the first byte of a two-byte header. */
void WriteScores(short category, ScoreList *list)
{
    config->scores[category] = *list;
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
        *configPacket = category;
        *(ScoreList *)(configPacket + scoreHeaderBytes) = *list;
        SendConfigRequest(putLegends, configPacket, scoreHeaderBytes + sizeof(ScoreList));
    } else
        WriteConfigFile();
}

/* Copy the current settings into the configuration even in the
   demonstration, which keeps changes in memory for this session. */
void WriteConfiguration(void)
{
    StoreSettings();
    if (demonstration)
        return;
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader))
        SendConfigRequest(putSettings, (Ptr)&config->settings, sizeof(ConfigSettings));
    else
        WriteConfigFile();
}

void CloseConfigFile(void)
{
    if (configFile == -1)
        ReportError(rfNumErr, configCloseError);
    FSClose(configFile);
    FlushVol(0, configPath.vRefNum);
    configFile = -1;
}

/* The default CONF 1000 resource is a complete 1,108-byte file image. */
void CreateConfig(void)
{
    ParamBlockRec request;
    Handle resource;
    Ptr source, destination;
    short i, error;

    resource = GetResource('CONF', defaultConfig);
    if (!resource)
        ReportError(ResError(), configCreateError);
    source = *resource;
    destination = (Ptr)config;
    for (i = 0; i < configBytes; i++)
        *destination++ = *source++;
    /* The demonstration uses the resource copy for the whole run.
       Mark it ready so the next read keeps any changes in memory. */
    if (demonstration)
        configReady = true;
    else {
        HDelete(configPath.vRefNum, configPath.parID, configPath.name);
        error = HCreate(configPath.vRefNum, configPath.parID, configPath.name, 'ORGN', 'ORCF');
        if (!error) {
            OpenConfigFile();
            request.ioParam.ioCompletion = 0;
            request.ioParam.ioRefNum = configFile;
            request.ioParam.ioMisc = (Ptr)configBytes;
            error = PBSetEOF(&request, false);
        }
        if (!error) {
            LockConfigFile();
            WriteConfigFile();
            UnlockConfigFile();
        }
        if (configFile != -1)
            CloseConfigFile();
        if (error != noErr) {
            HDelete(configPath.vRefNum, configPath.parID, configPath.name);
            ReportFileError(error, true);
        }
    }
}

/* Flush the leader's pending changes to the file as a single record. */
void ResetConfig(void)
{
    configPending = false;
    CheckConfigFile();
    OpenConfigFile();
    LockConfigFile();
    WriteConfigFile();
    UnlockConfigFile();
    CloseConfigFile();
}

/* The original tests for a negative count after decrementing but
   stops looping at zero. Preserve this distinction on the last try. */
void LockConfigFile(void)
{
    long ticks;
    ParamBlockRec request;
    short attempts, error;

    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = configFile;
    request.ioParam.ioReqCount = configBytes;
    request.ioParam.ioPosMode = fsFromStart;
    request.ioParam.ioPosOffset = 0;
    attempts = maximumAttempts;
    while (attempts > 0) {
        error = PBLockRange(&request, false);
        if (error == noErr)
            attempts = 0;
        else {
            if (--attempts < 0)
                ReportFileError(error, true);
            Delay(retryTicks + GameRandom(ticksPerSecond), &ticks);
        }
    }
}

/* An open writer may finish during the randomized delay. Clear the
   Finder file lock on permission errors before trying another open. */
void OpenConfigFile(void)
{
    long ticks;
    short attempts, error;

    attempts = maximumAttempts;
    while (attempts > 0) {
        error = HOpen(configPath.vRefNum, configPath.parID, configPath.name, fsRdWrShPerm, &configFile);
        if (error == noErr)
            attempts = 0;
        else {
            attempts--;
            switch (error) {
            case permErr:
                error = HRstFLock(configPath.vRefNum, configPath.parID, configPath.name);
                if (error != noErr)
                    attempts = 0;
                break;
            case opWrErr:
                Delay(retryTicks + GameRandom(ticksPerSecond), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error != noErr)
        ReportFileError(error, true);
}

/* Read preferences and both score tables together from byte zero.
   The file position left by the previous operation is irrelevant. */
void ReadConfigFile(void)
{
    ParamBlockRec request;
    short error;

    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = configFile;
    request.ioParam.ioBuffer = (Ptr)config;
    request.ioParam.ioReqCount = configBytes;
    request.ioParam.ioPosMode = fsFromStart;
    request.ioParam.ioPosOffset = 0;
    error = PBRead(&request, false);
    if (error != noErr)
        ReportFileError(error, true);
}

/* Release the same byte range LockConfigFile reserved, beginning
   at the file header and extending through the second score table. */
void UnlockConfigFile(void)
{
    ParamBlockRec request;

    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = configFile;
    request.ioParam.ioReqCount = configBytes;
    request.ioParam.ioPosMode = fsFromStart;
    request.ioParam.ioPosOffset = 0;
    PBUnlockRange(&request, false);
}

/* Loading the file is necessary only when the Finder modification
   date has changed. A missing file is created in the game folder. */
Boolean CheckConfigFile(void)
{
    HParamBlockRec request;
    short error;

    /* The demonstration keeps the defaults in memory for this run. */
    if (demonstration) {
        if (!configReady)
            CreateConfig();
        return false;
    }
    request.fileParam.ioCompletion = 0;
    request.fileParam.ioNamePtr = configPath.name;
    request.fileParam.ioVRefNum = configPath.vRefNum;
    request.fileParam.ioDirID = configPath.parID;
    request.fileParam.ioFVersNum = 0;
    request.fileParam.ioFDirIndex = 0;
    error = PBHGetFInfo(&request, false);
    if (error != noErr) {
        if (error == fnfErr) {
            CreateConfig();
            configCreated = true;
        }
        return true;
    }
    if (request.fileParam.ioFlFndrInfo.fdType != 'ORCF' ||
        request.fileParam.ioFlFndrInfo.fdCreator != 'ORGN')
        ConfigFailure(invalidFile);
    if (request.fileParam.ioFlMdDat != configModified) {
        configModified = request.fileParam.ioFlMdDat;
        return true;
    }
    return false;
}

/* Retry the entire record from byte zero if the error handler
   returns, even when the previous write transferred part of it. */
void WriteConfigFile(void)
{
    ParamBlockRec request;
    short error;

    do {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = configFile;
        request.ioParam.ioBuffer = (Ptr)config;
        request.ioParam.ioReqCount = configBytes;
        request.ioParam.ioPosMode = fsFromStart;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error != noErr)
            ConfigWriteError(error);
    } while (error != noErr);
}

/* Honor a single writer for up to five seconds. An accepted change
   marks the configuration for the delayed disk write in Main. */
void ProcessConfigRequest(ATPParamBlock *request)
{
    short mode, category;
    unsigned long now;

    configResponse = *request;
    now = TickCount();
    if (configLocked && now - lockTicks > configLockTick)
        configLocked = false;
    switch (configResponse.ATP.userData) {
    case stopService:
        SendConfigReply(0, 0);
        CloseMaster(true);
        break;
    case requestLock:
        if (configLocked)
            break;
        SendConfigReply(0, 0);
        configLocked = true;
        configLockTick = now;
        break;
    case getSettings:
        SendConfigReply((Ptr)&config->settings, sizeof(ConfigSettings));
        break;
    case getLegends:
        category = *configResponse.ATP.reqPointer;
        SendConfigReply((Ptr)&config->scores[category], sizeof(ScoreList));
        break;
    case putSettings:
        if (configLocked != false) {
            /* The master keeps its own network mode when a client replaces
               the other preferences. */
            mode = config->settings.network;
            config->settings = *(ConfigSettings *)configResponse.ATP.reqPointer;
            config->settings.network = mode;
            configPending = true;
            configTick = now;
            SendConfigReply(0, 0);
        }
        break;
    case putLegends:
        if (configLocked != false) {
            /* The first byte selects the score list. The list itself
               starts on the next word boundary. */
            category = *configResponse.ATP.reqPointer;
            config->scores[category] = *(ScoreList *)(configResponse.ATP.reqPointer + scoreHeaderBytes);
            configPending = true;
            configTick = now;
            SendConfigReply(0, 0);
        }
        break;
    case releaseLock:
        configLocked = false;
        SendConfigReply(0, 0);
        break;
    }
    if (configResponse.ATP.userData != stopService)
        ListenForConfig();
}

/* Remove the advertised name before closing the transaction socket.
   The packed name begins after the Name Binding Protocol record header. */
void CloseMaster(Boolean async)
{
    if (registeredName) {
        configName.NBP.ioCompletion = 0;
        configName.NBP.NBPPtrs.entityPtr = registeredName + nameHeaderBytes;
        PRemoveName(&configName, async);
        DisposPtr(registeredName);
        registeredName = 0;
    }
    if (configRequest.ATP.atpSocket) {
        configRequest.ATP.ioCompletion = 0;
        PCloseATPSkt(&configRequest, async);
    }
}

/* Confirm the last address before looking for one matching service.
   Store the result as a packed name for the next confirmation. */
Boolean FindService(void)
{
    Str255 type;
    enum { nameStride = sizeof(EntityName) / 3 };
    char result[100];
    EntityName entity;
    short error;

    /* ConfigInit allocates the name buffer once. serviceFound tells
       us whether it still describes a server worth confirming. */
    if (serviceFound) {
        configName.NBP.interval = lookupInterval;
        configName.NBP.count = lookupRetries;
        configName.NBP.NBPPtrs.entityPtr = (Ptr)serviceName;
        configName.NBP.parm.Confirm.confirmAddr = serviceAddress;
        error = PConfirmName(&configName, false);
        if (!error)
            return true;
        serviceFound = false;
    }
    if (!serviceFound) {
        GetIndString(type, applicationStrings, leaderName);
        NBPSetEntity((Ptr)&entity, (Ptr)networkObject, (Ptr)type, (Ptr)networkZone);
        configName.NBP.interval = lookupInterval;
        configName.NBP.count = lookupRetries;
        configName.NBP.NBPPtrs.entityPtr = (Ptr)&entity;
        configName.NBP.parm.Lookup.retBuffPtr = result;
        configName.NBP.parm.Lookup.retBuffSize = sizeof(result);
        configName.NBP.parm.Lookup.maxToGet = 1;
        error = PLookupName(&configName, false);
        if (!error && configName.NBP.parm.Lookup.numGotten > 0) {
            error = NBPExtract(result, 1, 1, serviceName, &serviceAddress);
            /* NBPExtract writes three fixed-width fields. Repack them
               in place as adjacent Pascal strings for NBP confirmation. */
            NBPSetEntity((Ptr)serviceName, (Ptr)serviceName,
                (Ptr)serviceName + nameStride, (Ptr)serviceName + 2 * nameStride);
            if (!error) {
                serviceFound = true;
                return true;
            }
        }
    }
    return false;
}

/* Open AppleTalk and its transaction service. Allow a request to
   reach a service running on this same Mac and remember the old setting. */
short OpenConfigNetwork(void)
{
    Str255 text;
    short error;

    error = MPPOpen();
    if (error == noErr)
        error = ATPLoad();
    if (error != noErr) {
        configMode = singleUser;
        GetIndString(text, applicationStrings, noAppleTalk);
        ShowWarning(text);
        return error;
    }
    if (systemInfo.atDrvrVersNum < leaderDriverVersion) {
        configMode = singleUser;
        GetIndString(text, applicationStrings, oldAppleTalk);
        ShowWarning(text);
        error = portNotCf;
    }
    if (error == noErr && selfSendEnabled) {
        configName.SETSELF.newSelfFlag = 1;
        PSetSelfSend(&configName, false);
        selfSendEnabled = configName.SETSELF.oldSelfFlag;
    }
    return error;
}

/* A recent change starts a full fifteen-second wait at shutdown.
   The original guards dialog disposal with the cursor handle. */
void MasterDelay(void)
{
    DialogPtr dialog;
    CursHandle cursor;
    unsigned long now;

    now = TickCount();
    if (now < configTick + saveDelay) {
        configTick = now;
        cursor = GetCursor(4);
        if (cursor) {
            MoveHHi((Handle)cursor);
            HLock((Handle)cursor);
            SetCursor(*cursor);
        }
        dialog = GetNewDialog(closingDialog, 0, (WindowPtr)-1);
        if (!dialog)
            ReportError(ResError(), configDelayError);
        else {
            CenterDialog(dialog);
            ShowWindow(dialog);
            DrawDialog(dialog);
            while (TickCount() < configTick + saveDelay)
                ;
            if (cursor)
                DisposDialog(dialog);
        }
        DisposHandle((Handle)cursor);
    }
}

/* Only one Mac advertises the service. A second would-be leader must
   switch to client mode before issuing any network updates. */
void OpenMaster(void)
{
    short error;
    DialogPtr dialog;
    Str255 object, type;
    short item;
    Rect bounds;
    short kind;
    Handle control;
    GrafPtr saved;

    error = noErr;
    if (FindService()) {
        dialog = OpenDialog(leaderFoundDialog);
        GetPort(&saved);
        SetPort(dialog);
        DrawDialog(dialog);
        GetDItem(dialog, 1, &kind, &control, &bounds);
        PenSize(3, 3);
        InsetRect(&bounds, -4, -4);
        FrameRoundRect(&bounds, 16, 16);
        PenSize(1, 1);
        if (!dialog)
            ReportError(ResError(), configOpenMasterError);
        else {
            do {
                ModalDialog(0, &item);
            } while (item != 1);
            SetPort(saved);
            DisposDialog(dialog);
        }

        /* Another master answered. Record the client choice locally
           first, then send it to the active master. */
        configMode = singleUser;
        LockScores();
        RefreshConfiguration();
        settings.network = networkUser;
        WriteConfiguration();
        UnlockScores();
        configMode = networkUser;
        LockScores();
        RefreshConfiguration();
        settings.network = networkUser;
        WriteConfiguration();
        UnlockScores();
        configMode = networkUser;
        SetConfigMode();
        error = leaderAlreadyExists;
    }
    if (error == noErr) {
        /* No other master answered. Save the application globals for
           the completion callback and request a local AppleTalk socket. */
        configA5 = SetCurrentA5();
        configRequest.ATP.atpSocket = 0;
        configRequest.ATP.addrBlock.aNet = 0;
        configRequest.ATP.addrBlock.aNode = 0;
        configRequest.ATP.addrBlock.aSocket = 0;
        error = POpenATPSkt(&configRequest, false);
    }
    if (error == noErr) {
        GetIndString(type, applicationStrings, leaderName);
        GetIndString(object, applicationStrings, applicationName);
        if (!registeredName) {
            /* One queue link, one address and a filler byte precede the
               three packed strings (object, type and zone). */
            registeredName = NewPtr(object[0] + type[0] + networkZone[0] +
                nameHeaderBytes + nameLengthBytes);
            if (!registeredName)
                error = MemError();
        }
        if (error == noErr) {
            /* Publish the name on that socket before listening for requests. */
            NBPSetNTE(registeredName, (Ptr)object, (Ptr)type, (Ptr)networkZone,
                configRequest.ATP.atpSocket);
            configName.NBP.ioCompletion = 0;
            configName.NBP.NBPPtrs.ntQElPtr = registeredName;
            configName.NBP.interval = lookupInterval;
            configName.NBP.count = lookupRetries;
            configName.NBP.parm.verifyFlag = true;
            error = PRegisterName(&configName, false);
        }
    }
    if (error == noErr)
        ListenForConfig();
    else if (error != leaderAlreadyExists) {
        GetIndString(object, applicationStrings, noLeader);
        ShowWarning(object);
    }
}

/* ATP carries the command in its four user bytes. One response buffer
   holds either a complete settings record or one score table. */
Boolean SendConfigRequest(short command, Ptr data, short length)
{
    BDSElement reply;
    ATPParamBlock request;
    short error;

    if (!data)
        data = configPacket;
    if (FindService()) {
        request.SREQ.userData = command;
        request.SREQ.atpFlags = 0;
        request.SREQ.addrBlock = serviceAddress;
        request.SREQ.reqPointer = data;
        request.SREQ.reqLength = length;
        request.SREQ.bdsPointer = (Ptr)&reply;
        reply.buffPtr = configPacket;
        reply.buffSize = packetBytes;
        request.OTH1.u0.numOfBuffs = 1;
        request.SREQ.timeOutVal = 1;
        request.SREQ.retryCount = 14;
        request.SREQ.numOfResps = 0;
        error = PSendRequest(&request, false);
        if (error == noErr)
            return true;
    }
    return false;
}

/* Send a single buffer asynchronously. The end-of-message flag
   tells the requester that this packet completes the reply. */
void SendConfigReply(Ptr data, short length)
{
    if (!data)
        data = configPacket;
    configResponse.ATP.ioCompletion = 0;
    configResponse.ATP.atpFlags = atpEOMvalue;
    configResponse.ATP.bdsPointer = (Ptr)&configReply;
    configReply.buffPtr = data;
    configReply.buffSize = length;
    configResponse.OTH1.u0.numOfBuffs = 1;
    configResponse.OTH2.bdsSize = 1;
    PSendResponse(&configResponse, true);
}

void ListenForConfig(void)
{
    configRequest.ATP.reqPointer = configPacket;
    configRequest.ATP.reqLength = packetBytes;
    configRequest.OTH1.u0.numOfBuffs = 1;
    configRequest.ATP.ioCompletion = (ProcPtr)ConfigCompletion;
    PGetRequest(&configRequest, true);
}

void ConfigFailure(short message)
{
    Str255 text;

    GetIndString(text, applicationStrings, message);
    ShowWarning(text);
    CloseConfig();
    ExitToShell();
}

void StoreSettings(void)
{
    config->settings = settings;
}

void ApplySettings(void)
{
    settings = config->settings;
}

void UpdateNetworkMenu(void)
{
    MenuHandle menu;
    Str255 text;

    menu = GetMenu(networkMenu);
    GetIndString(text, networkMenu, configMode + firstModeTitle);
    SetItem(menu, networkMenuItem, text);
}

/* WriteConfigFile retries after this routine returns. A protected
   disk is ejected so the player can change its write-protect tab. */
void ConfigWriteError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != wPrErr)
        ReportFileError(error, true);
    else {
        GetIndString(text, applicationStrings, writeProtectedMessage);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = configPath.vRefNum;
        PBEject(&request);
        ShowWarning(text);
    }
}

unsigned char configCloseError[16] = "\pConfCloseFile";
