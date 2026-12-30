/* Application startup, event loop and reporting errors. */
#include "main.h"

#pragma segment Main

/* Bring the persistent segments into memory first. The initialization
   and journal setup segments can be released as soon as they return. */
void main(void)
{
    UnloadSeg((Ptr)_DataInit);
    MaxApplZone();
    raftPaused = false;
    LoadDisplaySegment();
    LoadUnPackSegment();
    LoadModelSegment();
    LoadMain2Segment();
    LoadMain3Segment();
    LoadMessageSegment();
    LoadConfigSegment();

    InitializeApplication();
    UnloadSeg((Ptr)InitializeApplication);
    EndDialogInteraction();
    if (imageBuffer) {
        MoveHHi(imageBuffer);
        HLock(imageBuffer);
    }
    if (secondBuffer) {
        MoveHHi(secondBuffer);
        HLock(secondBuffer);
    }
    InitJournal();
    UnloadSeg((Ptr)InitJournal);
    QueueAction(TitleDialog);
    if (appleEventsAvailable)
        InstallAppleEvents();
    EventLoop();
}

/* Switch the active menus with the trail window. A session in progress
   changes the available File commands. */
void ActivateTrail(WindowPtr window, Boolean active)
{
    MenuHandle file;

    if (window == trailPort) {
        file = GetMHandle(1001);
        if (active && raftPaused) {
            raftPaused = false;
            if (sessionState) {
                EnableItem(file, 6);
                DisableItem(file, 1);
            } else {
                DisableItem(file, 6);
                EnableItem(file, 1);
            }
            DisableItem(GetMHandle(1002), 1);
            EnableMenu(1003);
            EnableMenu(1004);
            DrawMenuBar();
            InitCursor();
        } else if (!active && !raftPaused) {
            raftPaused = true;
            DisableItem(file, 6);
            DisableItem(file, 1);
            EnableItem(GetMHandle(1002), 1);
            DisableMenu(1003);
            DisableMenu(1004);
            StopEffect();
            DrawMenuBar();
        }
    }
}

/* Called from the application's event loop between messages. */
void ServiceIdle(void)
{
    ServiceSound();
    CheckConfigTimeout();
    ModelIdle();
}

/* Dispatch display events first. Between polls the display still
   receives a null event to service timers and animation. */
void ProcessEvents(void)
{
    Point where;
    EventRecord event;
    WindowPtr window;
    Boolean received;
    char key;

    ServiceIdle();
    if (openSavedJourney) {
        DisableItem(GetMHandle(1003), 1);
        RestoreJourney();
    }
    received = WaitNextEvent(everyEvent, &event, 0, mouseRegion);
    if (!DisplayEvent(&event) && received) {
        key = event.message & charCodeMask;
        switch (event.what) {
        case mouseDown:
            switch (FindWindow(event.where, &window)) {
            case inMenuBar:
                ProcessMenu(MenuSelect(event.where), event.modifiers);
                break;
            case inSysWindow:
                SystemClick(&event, window);
                break;
            case inContent:
                if (window != FrontWindow())
                    SelectWindow(window);
                break;
            case inDrag:
                DragWindow(window, event.where, &qd.screenBits.bounds);
                break;
            }
            break;
        case autoKey:
            if ((event.modifiers & cmdKey) || key == enterKey || key == returnKey)
                break;
            /* Other repeated keys fall through to normal input. */
        case keyDown:
            if (event.modifiers & cmdKey) {
                if (key == '.' && activeCancel)
                    PressButton(activeDialog, (unsigned short)activeCancel);
                else
                    ProcessMenu(MenuKey(key), event.modifiers);
            } else if ((key == enterKey || key == returnKey) && activeAccept)
                PressButton(activeDialog, (unsigned short)activeAccept);
            break;
        case updateEvt:
            break;
        case activateEvt:
            ActivateTrail((WindowPtr)event.message, (event.modifiers & activeFlag) != 0);
            break;
        case diskEvt:
            if ((event.message >> 16)) {
                where.h = 112;
                where.v = 80;
                DIBadMount(where, event.message);
            }
            break;
        case osEvt:
            if ((event.message >> 24) == suspendResumeMessage)
                ActivateTrail(FrontWindow(), (event.message & resumeFlag) != 0);
            break;
        case kHighLevelEvent:
            ProcessAppleEvents(event);
            break;
        }
    }
}

void CheckAppleError(OSErr result)
{
#pragma unused(result)
}

void EventLoop(void)
{
    quitting = 0;
    mouseRegion = NewRgn();
    do {
        ProcessEvents();
    } while (!quitting);
    ExitToShell();
}

/* Stop the sound and network callbacks before disposing of any windows
   they might still use. */
void QuitApplication(void)
{
    WindowPtr window;

    StopEffect();
    CloseModel();
    StopPackets();
    CloseConfig();
    HideDisplay(trailPort);
    while (window = FrontWindow()) {
        if (window == trailPort)
            CloseWindow(window);
        else if (((WindowPeek)window)->windowKind < 0)
            CloseDeskAcc(((WindowPeek)window)->windowKind);
    }
    ReleaseControlImages();
    FreeImageBuffers();
    RetainErrorResources();
    SetPort(priorTrailPort);
    quitting = 1;
}

void ClearAppleAction(void)
{
    CloseAction(MessageAction);
}

/* Each picture has two frames. The low bit selects the frame and
   the remaining bits select the monochrome and color resource pair. */
unsigned long TrailScene(ItemHandle item, ItemEvent *event)
{
    short picture, frame;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            picture = trailSceneFrames[displayGame->landmark + 1];
            frame = picture % 2;
            picture /= 2;
            SetItemPicture(item, 1, 5300 + picture, 15300 + picture, frame, displayDepth, false);
            StartTimer(item, 4);
        }
        return DIALOG_RESOURCE(sceneStyle, 5300);
    case tickItem:
        if (!(**item).suspendCount && displayHasColorQD) {
            switch (trailSceneFrames[displayGame->landmark + 1]) {
            case 3:
            case 4:
            case 5:
            case 7:
            case 9:
            case 11:
            case 12:
            case 13:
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

/* The left panel tracks the local wagon's ration icon. The timer
   requests a repaint only after the displayed model changes. */
unsigned long RationsPanel(ItemHandle item, ItemEvent *event)
{
    short rations;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5000, 15000, 0, displayDepth, false);
            displayedRations = displayGame->records[displayGame->slots[localSlot]].rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(rationsStyle, 5000);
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
            if (displayGame->landmark + 2 == 2 || displayGame->landmark + 2 == 3 || displayGame->landmark + 2 == 10 || displayGame->landmark + 2 == 13)
                ReplaceString(articleText, place, emptyArticle);
            ParamText(place, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(captionStyle, 5400);
    default:
        return 0;
        break; /* MPW keeps the unreachable success return below. */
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
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5200, 15200, 0, displayDepth, false);
            SetDPItem(item, 2, UpdateMap, 0);
        }
        return DIALOG_RESOURCE(mapStyle, 5200);
    case tickItem:
        if (arrivedLandmark != displayGame->landmark && displayGame->milesLeft == 0 && displayGame->landmark < 16 && previousLandmark != displayGame->landmark) {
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

/* Returning from the crossing must refresh the landmark view even
   though the model may still be at the same landmark. */
void RefreshLandmark(void)
{
    previousLandmark = displayGame->landmark - 1;
}

/* The right panel follows the shared pace. The hunt button checks
   for severe weather before checking whether the party can leave. */
unsigned long PacePanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5800, 15800, 0, displayDepth, false);
            displayedPace = displayGame->pace;
            SetButtonIcon(item, 5, 6050 + displayedPace, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(paceStyle, 5800);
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

/* The map and a landmark scene share the middle of the trail screen.
   At a stop, reopening the display can toggle between the two. */
void OpenTrail(void)
{
    if (arrivedLandmark > displayGame->landmark) {
        arrivedLandmark = -1;
        previousLandmark = -2;
    }
    QueueAction(RationsPanel);
    if (displayGame->milesLeft != 0 || displayGame->landmark >= 16 || previousLandmark == displayGame->landmark) {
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
    if (displayGame->flags & trainMoving)
        QueueAction(TimeOutAction);
    else
        QueueAction(ContinueAction);
    QueueAction(PacePanel);
    ClearDialogKeys();
}

/* Keep the error strings and help number in memory when the
   application clears its grow-zone hook. */
void RetainErrorResources(void)
{
    Handle resource;

    SetGrowZone(0);
    resource = GetResource('STR#', 1000);
    if (resource)
        HNoPurge(resource);
    resource = GetResource('STR#', 1001);
    if (resource)
        HNoPurge(resource);
    resource = GetResource('MECC', 2);
    if (resource)
        HNoPurge(resource);
    FreeAlert(1000);
}

/* Restore the application's A5 world while the Memory Manager asks
   for more space. Only a successful retry returns to the caller. */
pascal long ReleaseReserve(Size requested)
{
    Str255 message;
    Handle saved;
    long oldA5 = SetCurrentA5();

    saved = GZSaveHnd();
    if (saved)
        HLock(saved);
    if (memoryReserve) {
        DisposHandle(memoryReserve);
        memoryReserve = 0;
        if (CompactMem(requested) >= requested) {
            GetIndString(message, 1001, 1);
            CautionMessage(message);
            if (saved)
                HUnlock(saved);
            /* The diskette uses an unusual SetA5 declaration here.
               See the grow-zone notes in mac-diskette.md. */
            SetA5(oldA5);
            return 1;
        }
    }
    if (imageBuffer)
        DisposHandle(imageBuffer);
    if (secondBuffer)
        DisposHandle(secondBuffer);
    GetIndString(message, 1001, 6);
    ShowWarning(message);
    CloseConfig();
    StopPackets();
    ExitToShell();
}

/* Append the signed decimal error code to an existing Pascal string. */
void AppendNumber(short number, Str255 text)
{
    short place;
    short digit;
    Boolean started = false;

    if (number < 0) {
        number = -number;
        text[++text[0]] = '-';
    }
    for (place = 10000; place > 0; place /= 10) {
        for (digit = 0; number >= place; digit++)
            number -= place;
        if (digit || place == 1 || started) {
            text[++text[0]] = digit + '0';
            started = true;
        }
    }
}

/* The first 13 entries of STR# 1000 have the form "number,message".
   Return the text after the comma only for a complete code match. */
Boolean LookupError(const unsigned char *code, Str255 text)
{
    Handle resource;
    unsigned char *entry;
    unsigned char *output;
    const unsigned char *p;
    unsigned char i;
    unsigned char length;
    short count;

    resource = GetResource('STR#', 1000);
    if (resource) {
        entry = (unsigned char *)*resource;
        count = *(short *)entry;
        entry += 2;
        while (count--) {
            length = *entry++;
            i = 0;
            p = code + 1;
            while (*entry != ',') {
                if (i > code[0])
                    break;
                if (*entry != *p)
                    break;
                ++p;
                ++entry;
                i++;
            }
            if (*entry == ',' && i == code[0]) {
                ++entry;
                output = text;
                i = length - i - 1;
                *output++ = i;
                while (i--)
                    *output++ = *entry++;
                return true;
            }
            entry += length - i;
        }
    }
    return false;
}

/* Select the special out-of-memory message before adding the error
   number and product information. */
void ReportError(short code, const unsigned char *routine)
{
    Handle info;
    Str255 message, number, product;
    short index;

    InitCursor();
    message[0] = 0;
    number[0] = 0;
    product[0] = 0;
    if (code == memFullErr)
        index = 3;
    else
        index = 2;
    GetIndString(message, 1001, index);
    AppendNumber(code, number);
    info = GetResource('MECC', 2);
    if (info)
        CopyString((unsigned char *)*info, product);
    ParamText(message, number, routine, product);
    ShowCenteredDialog(1000);
    CloseConfig();
    StopPackets();
    ExitToShell();
}

/* Look up the system error by number and choose the recovery
   instruction according to whether play can continue. */
void ReportFileError(short code, Boolean fatal)
{
    Str255 message, number, action;
    Handle alert;
    Rect *bounds;

    message[0] = 0;
    number[0] = 0;
    AppendNumber(code, number);
    if (!LookupError(number, message))
        ReportError(code, diskReadError);
    if (fatal)
        GetIndString(action, 1000, 14);
    else
        GetIndString(action, 1000, 15);
    ParamText(message, action, 0, 0);
    alert = GetResource('ALRT', 1001);
    if (!alert)
        ReportError(ResError(), diskWriteError);
    HLock(alert);
    bounds = (Rect *)*alert;
    CenterDialogBounds(bounds);
    HUnlock(alert);
    StopAlert(1001, 0);
    if (fatal) {
        CloseConfig();
        StopPackets();
        ExitToShell();
    }
}
