/* Application startup, event loop and reporting errors. */
#include "main.h"

#pragma segment Main

/* Keep the main segments resident and unload initialization after startup. */
void main(void)
{
    UnloadSeg((Ptr) _DataInit);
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
    QueueAction(TitleDialog);
    if (appleEventsAvailable)
        InstallAppleEvents();
    if (powerManager && cpuIdle)
        DisableIdle();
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
    if (TickCount() > nextEventCheck) {
        do {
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
        } while (EventAvail(everyEvent, &event) != 0);
        nextEventCheck = TickCount() + 1;
    } else {
        event.what = nullEvent;
        DisplayEvent(&event);
    }
}

/* Keep dispatching events until a quit request returns control to the
   system. */
void EventLoop(void)
{
    quitting = 0;
    mouseRegion = NewRgn();
    nextEventCheck = TickCount() - 1;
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
    if (powerManager && cpuIdle)
        EnableIdle();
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
