#include "game.h"

#pragma segment Main

/* Config timestamps the pending change. Main uses an absolute
   deadline, so a tick counter wrap can cause an early reset. */
void CheckConfigTimeout(void)
{
    if (configPending && configTick + 900 <= TickCount())
        ResetConfig();
}

#pragma segment Config

/* Release the score list where it was locked. With no local file open,
   the network leader holds the lock. */
void UnlockScores(void)
{
    if (!demonstration) {
        if ((configMode == networkUser || configMode == networkLeader) && configFile == -1)
            SendConfigRequest(releaseLock, 0, 0);
        else {
            UnlockConfigFile();
            CloseConfigFile();
        }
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
        if (SendConfigRequest(getLegends, configPacket, 2))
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

/* Keep this Mac's network role when applying settings from the leader.
   For a local file, take the lock only when the saved copy has changed. */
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

/* Only a leader that opened AppleTalk successfully can start serving
   settings to the other players. */
void SetConfigMode(void)
{
    short error;

    if (configMode != networkLeader)
        CloseMaster(false);
    configMode = settings.network;
    if (configMode) {
        error = OpenConfigNetwork();
        if (error)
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
    if (!demonstration) {
        if ((configMode != networkUser && configMode != networkLeader) ||
            !SendConfigRequest(requestLock, 0, 0)) {
            if (configPending)
                ResetConfig();
            CheckConfigFile();
            OpenConfigFile();
            LockConfigFile();
            ReadConfigFile();
        }
    }
}

void RefreshScores(short category, ScoreList *list)
{
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
        *configPacket = category;
        if (SendConfigRequest(getLegends, configPacket, 2))
            config->scores[category] = *(ScoreList *)configPacket;
    }
    *list = config->scores[category];
}

/* When the leader supplies new settings, preserve this machine's choice
   of network role. */
void RefreshConfiguration(void)
{
    short mode;

    if (!demonstration) {
        if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
            if (SendConfigRequest(getSettings, 0, 0)) {
                mode = config->settings.network;
                config->settings = *(ConfigSettings *)configPacket;
                config->settings.network = mode;
            }
        }
        ApplySettings();
    }
}

/* The leader writes pending settings before freeing the network buffers.
   Restore local delivery of AppleTalk packets to its previous setting. */
void CloseConfig(void)
{
    if (configMode == networkLeader) {
        MasterDelay();
        CloseMaster(false);
        ResetConfig();
    }
    if (config)
        DisposePtr((Ptr)config);
    if (serviceName) {
        DisposePtr((Ptr)serviceName);
        serviceKnown = false;
    }
    if (configPacket)
        DisposePtr(configPacket);
    if (!configEnabled) {
        configName.SETSELF.newSelfFlag = configEnabled;
        PSetSelfSend(&configName, false);
    }
}

/* The first byte identifies the score category. The list starts at
   offset two so its fields stay on a word boundary. */
void WriteScores(short category, ScoreList *list)
{
    config->scores[category] = *list;
    if (configFile == -1 && (configMode == networkUser || configMode == networkLeader)) {
        *configPacket = category;
        *(ScoreList *)(configPacket + 2) = *list;
        SendConfigRequest(putLegends, configPacket, 2 + sizeof(ScoreList));
    } else
        WriteConfigFile();
}

/* Collect the current settings even in the demo. Only the full game
   sends them to the leader or writes them to disk. */
void WriteConfiguration(void)
{
    StoreSettings();
    if (!demonstration) {
        if (configFile == -1 && (configMode == networkUser || configMode == networkLeader))
            SendConfigRequest(putSettings, (Ptr)&config->settings, sizeof(ConfigSettings));
        else
            WriteConfigFile();
    }
}

void CloseConfigFile(void)
{
    if (configFile == -1)
        ReportError(-51, configCloseError);
    FSClose(configFile);
    FlushVol(0, configPath.vRefNum);
    configFile = -1;
}

/* The default CONF 1000 resource is a complete 1,108-byte file image.
   Demo mode keeps this image in memory and never creates the file. */
void CreateConfig(void)
{
    Str255 message;
    ParamBlockRec request;
    Handle resource;
    Ptr source, destination;
    short i, error;

    resource = GetResource('CONF', 1000);
    if (!resource)
        ReportError(ResError(), configCreateError);
    source = *resource;
    destination = (Ptr)config;
    for (i = 0; i < configBytes; i++)
        *destination++ = *source++;
    if (demonstration)
        demoConfigReady = true;
    else {
        HDelete(configPath.vRefNum, configPath.parID, configPath.name);
        error = HCreate(configPath.vRefNum, configPath.parID, configPath.name, 'OTCD', 'CDCF');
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
        if (error) {
            HDelete(configPath.vRefNum, configPath.parID, configPath.name);
            ReportFileError(error, true);
        } else if (systemInfo.systemVersion < 0x700) {
            GetIndString(message, 1001, 7);
            CautionMessage(message);
        }
    }
}

/* Commit the current scores and settings under the file lock, then
   release the file for the next user. */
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
    attempts = 20;
    while (attempts > 0) {
        error = PBLockRange(&request, false);
        if (!error)
            attempts = 0;
        else {
            if (--attempts < 0)
                ReportFileError(error, true);
            Delay(30 + GameRandom(60), &ticks);
        }
    }
}

/* Try to clear a file lock on error -54. When another writer has the
   file open (-49), wait a random number of ticks before trying again. */
void OpenConfigFile(void)
{
    long ticks;
    short attempts, error;

    attempts = 20;
    while (attempts > 0) {
        error = HOpen(configPath.vRefNum, configPath.parID, configPath.name, fsRdWrShPerm, &configFile);
        if (!error)
            attempts = 0;
        else {
            attempts--;
            switch (error) {
            case -54:
                error = HRstFLock(configPath.vRefNum, configPath.parID, configPath.name);
                if (error)
                    attempts = 0;
                break;
            case -49:
                Delay(30 + GameRandom(60), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error)
        ReportFileError(error, true);
}

/* The scores and settings form one fixed-size record at the start of the
   file. A short read is fatal. */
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
    if (error)
        ReportFileError(error, true);
}

/* Release the byte range occupied by the entire configuration record,
   including all score categories. */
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

/* Fall back to the Preferences folder for a locked volume or missing
   file. If neither location has a file, create one in the original
   directory. A changed modification date requests a reload. */
Boolean CheckConfigFile(void)
{
    HParamBlockRec request;
    Str255 name;
    long savedDirectory;
    short savedVolume, error;

    if (demonstration) {
        if (!demoConfigReady)
            CreateConfig();
        return false;
    }
    request.volumeParam.ioCompletion = 0;
    request.volumeParam.ioVolIndex = 0;
    request.volumeParam.ioVRefNum = configPath.vRefNum;
    request.volumeParam.ioNamePtr = name;
    error = PBHGetVInfo(&request, false);
    /* Either volume lock bit sends the search to Preferences. */
    if ((request.volumeParam.ioVAtrb & 0x8080) != 0 && !error)
        error = ConfigFolder();
    if (!error) {
        error = ResolveFile(&configPath);
        if (error == -43) {
            /* Remember where to create the file if the second lookup
               also returns file not found (-43). */
            savedVolume = configPath.vRefNum;
            savedDirectory = configPath.parID;
            error = ConfigFolder();
            if (!error) {
                error = ResolveFile(&configPath);
                if (error == -43) {
                    configPath.vRefNum = savedVolume;
                    configPath.parID = savedDirectory;
                }
            }
        }
    }
    if (error) {
        if (error == -43) {
            CreateConfig();
            configCreated = true;
        }
        return true;
    }
    if (!error) {
        request.fileParam.ioCompletion = 0;
        request.fileParam.ioNamePtr = configPath.name;
        request.fileParam.ioVRefNum = configPath.vRefNum;
        request.fileParam.ioDirID = configPath.parID;
        request.fileParam.ioFVersNum = 0;
        request.fileParam.ioFDirIndex = 0;
        error = PBHGetFInfo(&request, false);
    }
    if (request.fileParam.ioFlFndrInfo.fdType != 'CDCF' ||
        request.fileParam.ioFlFndrInfo.fdCreator != 'OTCD')
        ConfigFailure(12);
    if (request.fileParam.ioFlMdDat != configModified) {
        configModified = request.fileParam.ioFlMdDat;
        return true;
    }
    return false;
}

/* Retry the entire record from byte zero if the error handler lets the
   player continue. */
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
        if (error)
            ConfigWriteError(error);
    } while (error);
}

/* Honor a single writer for up to five seconds. An accepted change
   marks the configuration for the delayed disk write in Main. */
void ProcessConfigRequest(ATPParamBlock *request)
{
    short mode, category;
    unsigned long now;

    configResponse = *request;
    now = TickCount();
    if (configLocked && now - 300 > configLockTick)
        configLocked = false;
    switch (configResponse.ATP.userData) {
    case stopService:
        SendConfigReply(0, 0);
        CloseMaster(true);
        break;
    case requestLock:
        if (!configLocked) {
            SendConfigReply(0, 0);
            configLocked = true;
            configLockTick = now;
        }
        break;
    case getSettings:
        SendConfigReply((Ptr)&config->settings, sizeof(ConfigSettings));
        break;
    case getLegends:
        category = *configResponse.ATP.reqPointer;
        SendConfigReply((Ptr)&config->scores[category], sizeof(ScoreList));
        break;
    case putSettings:
        if (configLocked) {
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
        if (configLocked) {
            /* The first byte selects the score list. The list itself
               starts on the next word boundary. */
            category = *configResponse.ATP.reqPointer;
            config->scores[category] = *(ScoreList *)(configResponse.ATP.reqPointer + 2);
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

/* Withdraw the service name before closing the socket that answers
   requests for scores and settings. */
void CloseMaster(Boolean async)
{
    if (registeredName) {
        configName.NBP.ioCompletion = 0;
        configName.NBP.NBPPtrs.entityPtr = registeredName + 9;
        PRemoveName(&configName, async);
        DisposePtr(registeredName);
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

    if (serviceKnown) {
        configName.NBP.interval = 2;
        configName.NBP.count = 4;
        configName.NBP.NBPPtrs.entityPtr = (Ptr)serviceName;
        configName.NBP.parm.Confirm.confirmAddr = serviceAddress;
        error = PConfirmName(&configName, false);
        if (!error)
            return true;
        serviceKnown = false;
    }
    if (!serviceKnown) {
        GetIndString(type, 3000, 9);
        NBPSetEntity((Ptr)&entity, (Ptr)networkObject, (Ptr)type, (Ptr)networkZone);
        configName.NBP.interval = 2;
        configName.NBP.count = 4;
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
                serviceKnown = true;
                return true;
            }
        }
    }
    return false;
}

/* Check the AppleTalk driver before enabling local packet delivery so a
   machine can contact its own configuration service. */
short OpenConfigNetwork(void)
{
    Str255 text;
    short error;

    error = MPPOpen();
    if (!error)
        error = ATPLoad();
    if (error) {
        configMode = singleUser;
        GetIndString(text, 3000, 13);
        ShowWarning(text);
        return error;
    }
    if (systemInfo.atDrvrVersNum < 48) {
        configMode = singleUser;
        GetIndString(text, 3000, 15);
        ShowWarning(text);
        error = -98;
    }
    if (!error && configEnabled) {
        configName.SETSELF.newSelfFlag = 1;
        PSetSelfSend(&configName, false);
        configEnabled = configName.SETSELF.oldSelfFlag;
    }
    return error;
}

/* Keep the master available for fifteen seconds after a recent write.
   The original guards dialog disposal with the cursor handle. */
void MasterDelay(void)
{
    DialogPtr dialog;
    CursHandle cursor;
    unsigned long now;

    now = TickCount();
    if (now < configTick + 900) {
        configTick = now;
        cursor = GetCursor(4);
        if (cursor) {
            MoveHHi((Handle)cursor);
            HLock((Handle)cursor);
            SetCursor(*cursor);
        }
        dialog = GetNewDialog(2030, 0, (WindowPtr)-1);
        if (!dialog)
            ReportError(ResError(), configDelayError);
        else {
            CenterDialog(dialog);
            ShowWindow(dialog);
            DrawDialog(dialog);
            while (TickCount() < configTick + 900)
                ;
            if (cursor)
                DisposeDialog(dialog);
        }
        DisposeHandle((Handle)cursor);
    }
}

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

    error = 0;
    if (FindService()) {
        dialog = OpenDialog(2061);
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
            DisposeDialog(dialog);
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
        error = 1;
    }
    if (!error) {
        /* No other master answered. Save the application globals for
           the completion callback and request a local AppleTalk socket. */
        configA5 = SetCurrentA5();
        configRequest.ATP.atpSocket = 0;
        configRequest.ATP.addrBlock.aNet = 0;
        configRequest.ATP.addrBlock.aNode = 0;
        configRequest.ATP.addrBlock.aSocket = 0;
        error = POpenATPSkt(&configRequest, false);
    }
    if (!error) {
        GetIndString(type, 3000, 9);
        GetIndString(object, 3000, 10);
        if (!registeredName) {
            registeredName = NewPtr((short)(object[0] + type[0] + networkZone[0] + 12));
            if (!registeredName)
                error = MemError();
        }
        if (!error) {
            /* Register the name on that socket before listening for requests. */
            NBPSetNTE(registeredName, (Ptr)object, (Ptr)type, (Ptr)networkZone,
                configRequest.ATP.atpSocket);
            configName.NBP.ioCompletion = 0;
            configName.NBP.NBPPtrs.ntQElPtr = registeredName;
            configName.NBP.interval = 2;
            configName.NBP.count = 4;
            configName.NBP.parm.verifyFlag = true;
            error = PRegisterName(&configName, false);
        }
    }
    if (!error)
        ListenForConfig();
    else if (error != 1) {
        GetIndString(object, 3000, 14);
        ShowWarning(object);
    }
}

/* Send the command in the AppleTalk transaction header. The single reply
   goes into configPacket even when the request used a separate buffer. */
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
        request.SREQ.filler = 1;
        request.SREQ.timeOutVal = 1;
        request.SREQ.retryCount = 14;
        request.SREQ.numOfResps = 0;
        error = PSendRequest(&request, false);
        if (!error)
            return true;
    }
    return false;
}

/* The reply is asynchronous. Keep the data in a buffer that remains
   valid after this call returns. */
void SendConfigReply(Ptr data, short length)
{
    if (!data)
        data = configPacket;
    configResponse.ATP.ioCompletion = 0;
    configResponse.ATP.atpFlags = 16;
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

    GetIndString(text, 3000, message);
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

/* Before System 7, the System folder's working directory reference
   lives in the BootDrive low-memory global. */
short ConfigFolder(void)
{
    long directory;
    short volume;
    Str255 name;
    WDPBRec request;
    short error;

    if (systemInfo.systemVersion >= 0x700)
        error = FindFolder((short)0x8000, 'pref', false, &volume, &directory);
    else {
        request.ioCompletion = 0;
        request.ioNamePtr = name;
        request.ioVRefNum = *(short *)0x210;
        request.ioWDIndex = 0;
        request.ioWDProcID = 0;
        request.ioWDVRefNum = 0;
        error = PBGetWDInfo(&request, false);
        volume = request.ioVRefNum;
        directory = request.ioWDDirID;
    }
    if (!error) {
        configPath.vRefNum = volume;
        configPath.parID = directory;
    }
    return error;
}

void UpdateNetworkMenu(void)
{
    MenuHandle menu;
    Str255 text;

    menu = GetMenu(1004);
    GetIndString(text, 1004, configMode + 4);
    SetItem(menu, 6, text);
}

/* Eject a write-protected disk (-44) so the player can unlock it before
   the next attempt. Other write errors stop the game. */
void ConfigWriteError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != -44)
        ReportFileError(error, true);
    else {
        GetIndString(text, 3000, 17);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = configPath.vRefNum;
        PBEject(&request);
        ShowWarning(text);
    }
}

void LoadConfigSegment(void)
{
}
