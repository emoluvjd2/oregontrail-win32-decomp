/* Main keeps the event loop, packet delivery and trail display in memory.
   The sound queue shares the segment and lives in sound.c. */
#include <AppleTalk.h>
#include <Dialogs.h>
#include <AppleEvents.h>
#include <Retrace.h>
#include <Sound.h>
#include <Desk.h>
#include <Lists.h>
#include <DiskInit.h>
#include <OSEvents.h>
#include <Scrap.h>
#include <Traps.h>
#include <GestaltEqu.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <TextEdit.h>
#include <Files.h>
#include <Fonts.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>
#include "items.h"
#include "wagon.h"
#include "images.h"

enum {
    enterKey = 3, backspaceKey = 8, tabKey = 9, returnKey = 13,
    escapeKey = 27, leftKey = 28, rightKey = 29, upKey = 30,
    downKey = 31, deleteKey = 127
};

typedef struct {
    Boolean hasColorQuickDraw;
    Boolean color;
    Rect bounds;
    GrafPtr world;
    GrafPort port;
    GDHandle device;
    short depth;
    short purgeable;
    Handle pixels;
    long size;
    GrafPtr savedPort;
    GDHandle savedDevice;
    short signal;
    SpriteState *first;
    SpriteState *last;
    void (*background)(Rect *);
    void (*signalProc)(short);
} Animator;
void CloseAnimator(Animator *animator);
SpriteState *CreateSprite(Animator *animator, short scriptID, short index,
                          SpriteFrame *images, SpriteFrame *masks, short count,
                          short transferMode);
void MoveSprite(SpriteState *sprite);
void SetSpriteFrame(SpriteState *sprite, short frame);
void SetFrameRange(SpriteState *sprite, short first, short current, short last,
                   void (*frameProc)(SpriteState *));
void ShowSprite(SpriteState *sprite);
void DisableMenu(short id);
void EnableMenu(short id);
ItemHandle FindItem(ItemHandle item, short index);

enum {
    needOx = 1, needWheel = 2, needAxle = 4, needTongue = 8,
    wagonHunting = 16, wagonShopping = 32, wagonPaused = 128
};
pascal void FrameDialogItem(DialogPtr dialog, short item);
short ControlSelected(DialogPtr dialog, short item);
Handle DialogItem(DialogPtr dialog, short item);
void SetItemValue(DialogPtr dialog, short item, short state);
Point RectSize(const Rect *bounds);
short CountFlags(const Model *model, short slot,
                 unsigned char mask, unsigned char extraMask);
pascal short FindString(const unsigned char *pattern, const unsigned char *text);
void RetainErrorResources(void);
void AppendNumber(short number, Str255 text);
Boolean LookupError(const unsigned char *code, Str255 text);
short PreviousLine(const unsigned char *text, short *end);
short CountLines(const unsigned char *text);

typedef struct {
    short state;
    short iconID;
    Handle mono;
    CIconHandle color;
    Str255 text;
} IconInfo, **IconInfoHandle;
void ReleaseIcons(IconInfoHandle item);
void SetIconText(IconInfoHandle item, const unsigned char *text);
void DisposeImages(ImageListHandle list);
void ItemText(ItemHandle item, short index, Str255 text);
void SetDefaultButton(DialogPtr dialog, short button, short frame);

Model *game;

Model *displayGame;

enum { kansasRiver = 0, bigBlueRiver = 1, greenRiver = 8, snakeRiver = 11 };
Boolean CheckPartySupplies(void);
void IconBounds(ItemHandle item, Rect *bounds);

/* The 586-byte message includes Fragment. The 1.0 header uses 14
   bytes. The later sender route takes two more bytes from the payload. */
enum { packetCount = 16, maxPayload = 572, maxPlayers = 32, broadcast = 255 };

typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    long retryAt;
    unsigned char retryCount, recipients;
    unsigned char acknowledged[maxPlayers];
    MPPParamBlock request;
    unsigned char frame[36];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12;
    char payload[maxPayload];
} Packet;

enum { retryTicks = 15, retryLimit = 40, drainTimeoutTicks = 300 };

Packet *outbox;
short network;

short outboxFull;

long nextSerial;

unsigned char sender;

unsigned char players;
short CountAvailablePackets(void);

Packet *ReservePacket(void);
long QueueMessage(unsigned char kind, unsigned char recipient, Ptr data,
                  short length, unsigned char flags);
long SendMessage(unsigned char kind, unsigned char recipient,
                 void *data, short length, Boolean flag);
void SendPartyEvent(unsigned char recipient, unsigned char kind,
                    unsigned char detail, unsigned char first);

char localSlot;
void SendModelCommand(unsigned char command, unsigned char detail, long value);

typedef struct {
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12;
} Fragment;

typedef struct {
    void (*receive)(Ptr);
    unsigned char kind;
} MessageHandler;

MessageHandler handlers[12];

short handlerCount;
void ResetHandlers(void);
void DrainMessages(void);

typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;
void CloseModel(void);
ItemHandle FindAction(ItemAction action);
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void CheckTimers(void);
void LoadDisplaySegment(void);
void LoadUnPackSegment(void);
void LoadModelSegment(void);
void LoadMain2Segment(void);
void LoadMain3Segment(void);
void LoadMessageSegment(void);
void LoadConfigSegment(void);

Ptr sessionValue;
void SetSessionValue(Ptr value);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
unsigned long MessageAction(ItemHandle, ItemEvent *);

short sessionState;

Model *savedGame;
void ModelIdle(void);
void ResetConfig(void);

Boolean configPending;

unsigned long configTick;
void CheckConfigTimeout(void);
void ServiceIdle(void);

Boolean colorDisplay;
short UseItemStyle(ItemHandle item, ItemStyle *style);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemAlignment(ItemHandle item, short index, short value);

pascal void NumToString(long number, Str255 text);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
unsigned long RiverDialog(ItemHandle, ItemEvent *);

short displayDepth = 1;

GDHandle displayDevice;
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);

short previousLandmark = -2;
void FormatAmount(long value, Str255 text);
pascal void AppendString(const unsigned char *suffix, Str255 text);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
unsigned long ShowStatus(ItemHandle item, ItemEvent *event);
void SetImageDepth(ImageListHandle list, short requested);
void KeepImages(ImageListHandle list, short start, short count);
void DrawImage(ImageListHandle list, short index, const Rect *area, short mode);

short mapMiles;

short arrivedLandmark = -1;
void DrawMap(void);
void OpenMapPaths(void);
void CloseMapPaths(void);
unsigned long UpdateMap(ItemHandle item, ItemEvent *event);
unsigned long MapPanel(ItemHandle item, ItemEvent *event);
void BroadcastTrailAction(unsigned char action, unsigned char detail);
unsigned long NoTollMoney(ItemHandle item, ItemEvent *event);
unsigned long ContinueAction(ItemHandle item, ItemEvent *event);
void SendRoute(unsigned char route);
void ResumeTravel(long action, long detail);
unsigned long ChooseRoute(ItemHandle item, ItemEvent *event);
unsigned long TravelBlocked(ItemHandle item, ItemEvent *event);
unsigned long TimeOutAction(ItemHandle item, ItemEvent *event);
void PauseTravel(long action, long detail);
unsigned long ShowTrail(ItemHandle item, ItemEvent *event);
void OpenTrail(void);
unsigned long ChoosePace(ItemHandle item, ItemEvent *event);
unsigned long ChooseRations(ItemHandle item, ItemEvent *event);

short displayedRations;
unsigned long TrailDialog(ItemHandle, ItemEvent *);
unsigned long WagonStatus(ItemHandle, ItemEvent *);
void VisitStore(void);
unsigned long RationsPanel(ItemHandle item, ItemEvent *event);
void BeginTalk(void);

unsigned char filterRoutine[14] = "\pPktAddFilter";
pascal void EditString(Str255 text, unsigned char start, unsigned char length,
                       const unsigned char *replacement);
pascal Boolean ReplaceString(const unsigned char *key, Str255 text, const unsigned char *value);

GrafPtr trailPort;

ItemHandle activeDialog;

short activeCancel, activeAccept;
void RestoreDialogKeys(void);
void PressButton(ItemHandle dialog, unsigned short index);

Handle imageBuffer, secondBuffer;
void FreeImageBuffers(void);

SysEnvRec systemInfo;
void ResetSurface(Animator *animator, short depth, GDHandle device);
void ShiftSprite(SpriteState *sprite, short ticks, short dx, short dy);

Boolean raftPaused;
Boolean displayHasColorQD;
void CyclePictureColors(void);
void RestoreJourney(void);
unsigned long TitleDialog(ItemHandle item, ItemEvent *event);
void CloseConfig(void);
void HuntRequest(void);
unsigned long HuntBadWeather(ItemHandle item, ItemEvent *event);

unsigned char articleText[6] = "\pthe ";

unsigned char emptyArticle[2];
unsigned long LandmarkCaption(ItemHandle item, ItemEvent *event);
void ProcessMenu(long choice, short modifiers);

short appleEventsAvailable;
void InstallAppleEvents(void);
void ProcessAppleEvents(EventRecord event);

Boolean openSavedJourney;
void ClearAppleAction(void);

/* Entry zero precedes the starting point. Frame 13 is shared by
   several landmarks. The animated and still scenes use the same list. */
enum { trailStopCount = 18 };
short trailSceneFrames[];
unsigned long TrailScene(ItemHandle item, ItemEvent *event);

short displayedPace;
void BeginTrade(void);
unsigned long PacePanel(ItemHandle item, ItemEvent *event);

ColorSpec trailColors[8];

SpriteState *trailLandmark;

long trailFrameCount, trailTicks;

short trailMiles;

long lastTrailTick, lastLandmarkX;
void ReadTrailColors(void);
Boolean UpdateTrailColors(void);

#define TRAIL_WIDTH(s) ((s)->current.destination.right - (s)->current.destination.left)

#define TRAIL_HEIGHT(s) ((s)->current.destination.bottom - (s)->current.destination.top)

#define AT_LANDMARK (trailLandmark->current.position.h == 254 - TRAIL_WIDTH(trailLandmark))

void ScrollTrailGround(SpriteState *sprite);
void ScrollTrailSky(SpriteState *sprite);
void AnimateTrailWagon(SpriteState *sprite);
void AdvanceLandmark(SpriteState *sprite);

SpriteFrame *trailFrames;

ImageListHandle trailImages;

Animator trailAnimator;

unsigned char trailPace;

unsigned long nextTrailStep;
unsigned long TrailAnimation(ItemHandle item, ItemEvent *event);

GrafPtr priorTrailPort;

ModelClock *packetClock;

SndChannelPtr soundChannel;
void InitializeApplication(void);
void HideDisplay(WindowPtr window);

Handle memoryReserve;
Boolean DisplayEvent(EventRecord *event);

unsigned char centeredAlertError[];

unsigned char openModalError[];
void EndDialogInteraction(void);
void StopEffect(void);
void PrepareAlert(Str255 text);
void CautionMessage(Str255 text);
void ShowWarning(Str255 text);
void CenterDialog(DialogPtr dialog);
short ShowCenteredDialog(short number);
void CenterDialogBounds(Rect *bounds);

unsigned char emptyTrimmed[2] = "\p";

ImageListHandle controlImages;
void ReleaseControlImages(void);

Boolean socketOpen;

MPPParamBlock socketInfo;

Ptr receiveArea;

Ptr sendArea;
void StopPackets(void);

short quitting;

RgnHandle mouseRegion;
void ActivateTrail(WindowPtr window, Boolean active);
void ProcessEvents(void);
void EventLoop(void);
void ReportError(short code, const unsigned char *routine);
void LoadButtonIcon(IconInfoHandle info);
void DrawButtonIcon(ItemHandle item, unsigned char state);
Boolean TrackButtonIcon(ItemHandle item);
void DrawButtonText(ItemHandle item);
void DrawIconButton(ItemHandle item, Boolean icon, Boolean text);
void SetButtonIcon(ItemHandle item, short index, short iconID, Boolean draw);

typedef struct {
    Rect bounds;
    short value, visible, maximum, minimum, procedure;
    long iconID;
    Str255 text;
} ButtonTemplate, **ButtonTemplateHandle;
unsigned long CustomControl(ItemHandle item, ItemEvent *event);
void SendRestDays(unsigned char days);
void RequestRest(long action, long days);
unsigned long InvalidRestDays(ItemHandle item, ItemEvent *event);
unsigned long RestDialog(ItemHandle item, ItemEvent *event);
void ServiceSound(void);

unsigned char getAlertError[10] = "\pGetAlert";

unsigned char diskReadError[12] = "\pDiskError";

unsigned char diskWriteError[12] = "\pDiskError";

/* QuickDraw's desktop region handle (SysEqu.h, GrayRgn). */
#define desktopRegion ((RgnHandle *)0x09ee)

enum { resumeFlag = 1 };
void InitJournal(void);

#pragma segment Main

/* Expand the frame four pixels beyond the button so the thick outline
   clears its face. */
void FrameButton(ControlHandle button)
{
    Rect bounds;

    PenSize(3, 3);
    bounds = (**button).contrlRect;
    InsetRect(&bounds, -4, -4);
    FrameRoundRect(&bounds, 16, 16);
    PenSize(1, 1);
}

/* Draw a thick rounded frame around the dialog item, preserving the
   caller's pen settings. */
pascal void FrameDialogItem(DialogPtr dialog, short item)
{
    Rect bounds;
    Handle control;
    short kind;
    PenState savedPen;

    GetDItem(dialog, item, &kind, &control, &bounds);
    GetPenState(&savedPen);
    PenSize(3, 3);
    FrameRoundRect(&bounds, 16, 16);
    SetPenState(&savedPen);
}

/* A checked control counts only if visible, enabled and positioned
   with its upper left corner in the dialog's port. */
short ControlSelected(DialogPtr dialog, short item)
{
    short kind;
    ControlHandle control;
    union {
        Rect rect;
        Point topLeft;
    } bounds;

    GetDItem(dialog, item, &kind, (Handle *)&control, &bounds.rect);
    return GetCtlValue(control) && (**control).contrlHilite != 255 &&
           (**control).contrlVis != 0 && PtInRect(bounds.topLeft, &dialog->portRect);
}

Handle DialogItem(DialogPtr dialog, short item)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, item, &kind, &control, &bounds);
    return control;
}

void DialogBounds(DialogPtr dialog, short item, Rect *bounds)
{
    short kind;
    Handle control;

    GetDItem(dialog, item, &kind, &control, bounds);
}

void SetItemValue(DialogPtr dialog, short item, short state)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, item, &kind, &control, &bounds);
    SetCtlValue((ControlHandle)control, state);
}

/* Only change controls whose current state disagrees with the selected
   item in this group. */
void SelectRadioButton(DialogPtr dialog, short first, short last, short selected)
{
    short item;
    Boolean checked;

    for (item = first; item <= last; ++item) {
        if ((checked = ControlSelected(dialog, item)) && item != selected)
            SetItemValue(dialog, item, 0);
        else if (!checked && item == selected)
            SetItemValue(dialog, item, 1);
    }
}

Point RectSize(const Rect *bounds)
{
    Point size;

    size.h = bounds->right - bounds->left;
    size.v = bounds->bottom - bounds->top;
    return size;
}

/* A limit of two uses only the low bit. Other nonzero limits take
   the remainder after negating negative results in a signed short. */
short GameRandom(short limit)
{
    short value;

    switch (limit) {
    case 0:
        return 0;
    case 2:
        return Random() & 1;
    default:
        if ((value = Random()) < 0)
            value = -value;
        return value % limit;
    }
}

/* A negative slot selects the entire active list. An occupied slot
   can contribute twice, once for each mask with at least one hit. */
short CountFlags(const Model *model, short slot,
                 unsigned char mask, unsigned char extraMask)
{
    const Record *record;
    short i;
    short count = 0;

    if (slot < 0) {
        for (i = 0; i < model->slotCount; ++i) {
            if (model->slots[i] != 255) {
                record = &model->records[model->slots[i]];
                if (record->wagonFlags & mask)
                    ++count;
                if (record->extraFlags & extraMask)
                    ++count;
            }
        }
    } else if (slot < model->slotCount && model->slots[slot] != 255) {
        record = &model->records[model->slots[slot]];
        if (record->wagonFlags & mask)
            ++count;
        if (record->extraFlags & extraMask)
            ++count;
    }
    return count;
}

/* Compare the Pascal lengths first, then compare each byte exactly,
   including case. */
pascal Boolean SameString(const unsigned char *first, const unsigned char *second)
{
    short count;

    if (*first != *second)
        return false;
    count = *first;
    while (count > 0) {
        if (*++first != *++second)
            return false;
        --count;
    }
    return true;
}

/* Return the zero-based position of a nonempty pattern, or -1.
   After a partial match, resume one byte past the attempted start. */
pascal short FindString(const unsigned char *pattern, const unsigned char *text)
{
    short length;
    short remaining;
    short index;
    short available;
    short count;
    const unsigned char *start;
    const unsigned char *p;

    remaining = *text++;
    length = *pattern++;
    index = 0;
    while (remaining) {
        if (*pattern == *text) {
            start = text;
            available = remaining;
            p = pattern;
            count = length;
            while (remaining && count) {
                --count;
                --remaining;
                if (*p++ != *text++)
                    break;
                if (!count)
                    return index;
            }
            text = start;
            remaining = available;
        }
        ++index;
        ++text;
        --remaining;
    }
    return -1;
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

/* Start with end at the last character. Leave it just before the
   preceding carriage return, or at -1 after reaching the first line. */
short PreviousLine(const unsigned char *text, short *end)
{
    short i;
    short count = 0;

    i = *end;
    text += i;
    while (i && *text-- != 13) {
        count++;
        i--;
    }
    i--;
    *end = i;
    return count;
}

/* Even an empty caption occupies one line. */
short CountLines(const unsigned char *text)
{
    short count = 0;
    short end;

    end = text[0];
    do {
        count++;
        PreviousLine(text, &end);
    } while (end >= 0);
    return count;
}

/* Dispose of the color icon directly. Its monochrome counterpart
   belongs to the Resource Manager. */
void ReleaseIcons(IconInfoHandle item)
{
    if (item) {
        if ((**item).color) {
            DisposCIcon((**item).color);
            (**item).color = 0;
        }
        if ((**item).mono) {
            HPurge((**item).mono);
            (**item).mono = 0;
        }
    }
}

/* The handle keeps the twelve-byte icon information, then exactly
   the length byte and characters of the new Pascal caption. */
void SetIconText(IconInfoHandle item, const unsigned char *text)
{
    SetHandleSize((Handle)item, text[0] + 13);
    BlockMove(text, (**item).text, text[0] + 1);
}

/* Enter flashes the default button for eight ticks. Tab cycles
   through edit fields. GetDItem uses one-based indices, but the
   dialog stores a zero-based editField and a count minus one. */
Boolean DialogKey(DialogPtr dialog, EventRecord *event, short *item)
{
    signed char key;
    short current;
    short last;
    short next;
    long finalTicks;
    short kind;
    Handle control;
    Rect bounds;

    key = charCodeMask & event->message;
    if (event->what == keyDown && (key == returnKey || key == enterKey)) {
        *item = ((DialogPeek)dialog)->aDefItem;
        HiliteControl((ControlHandle)DialogItem(dialog, *item), 1);
        Delay(8, &finalTicks);
        HiliteControl((ControlHandle)DialogItem(dialog, *item), 0);
        return true;
    }
    if ((event->what == keyDown || event->what == autoKey)
        && key == tabKey && ((DialogPeek)dialog)->editField >= 0) {
        current = ((DialogPeek)dialog)->editField + 1;
        last = **(short **)((DialogPeek)dialog)->items + 1;
        next = current < last ? current + 1 : 1;
        while (next != current) {
            GetDItem(dialog, next, &kind, &control, &bounds);
            if ((kind & ~itemDisable) == editText)
                break;
            next = next < last ? next + 1 : 1;
        }
        SelIText(dialog, next, 0, 32767);
        return true;
    }
    return false;
}

/* The frame is a disabled user item around the default button.
   When it moves, invalidate the old border and the new frame. */
void SetDefaultButton(DialogPtr dialog, short button, short frame)
{
    short kind;
    Handle control;
    Rect newFrame;
    Rect oldFrame;
    GrafPtr savedPort;

    GetDItem(dialog, button, &kind, &control, &newFrame);
    InsetRect(&newFrame, -4, -4);
    GetDItem(dialog, frame, &kind, &control, &oldFrame);
    SetDItem(dialog, frame, userItem | itemDisable, (Handle)FrameDialogItem, &newFrame);
    ((DialogPeek)dialog)->aDefItem = button;
    if (!EqualRect(&newFrame, &oldFrame) && ((WindowPeek)dialog)->visible) {
        GetPort(&savedPort);
        SetPort(dialog);
        InvalRect(&oldFrame);
        InsetRect(&oldFrame, 4, 4);
        ValidRect(&oldFrame);
        InvalRect(&newFrame);
        SetPort(savedPort);
    }
}

void IconBounds(ItemHandle item, Rect *bounds)
{
    *bounds = (**item).bounds;
    if (bounds->right - bounds->left > 42)
        bounds->right = bounds->left + 42;
    bounds->top = (bounds->bottom + bounds->top - 46) / 2;
    bounds->bottom = bounds->top + 46;
}

/* Status zero identifies a free slot. The drain loop waits for the
   entire outbox to be free. */
short CountAvailablePackets(void)
{
    short freeCount;
    short i;
    Packet *packet;

    packet = outbox;
    freeCount = 0;
    for (i = 0; i < packetCount; ++i, packet++)
        if (!packet->status)
            ++freeCount;
    return freeCount;
}

/* The successful reservation stays busy until QueueMessage fills it.
   A full queue returns -1, distinct from an unused pointer. */
Packet *ReservePacket(void)
{
    short i;
    Packet *packet;

    packet = outbox;
    for (i = 0; i < packetCount; ++i, packet++) {
        ++packet->busy;
        if (!packet->status && packet->busy == 1)
            return packet;
        --packet->busy;
    }
    outboxFull = 1;
    return (Packet *)-1;
}

/* Each fragment has a 14-byte header starting at serial. Only the
   payload counts against maxPayload. Return the first serial number. */
long QueueMessage(unsigned char kind, unsigned char recipient, Ptr data,
                  short length, unsigned char flags)
{
    AddrBlock address;
    short parts;
    short part;
    short size;
    short i;
    long first;
    Packet *packet;

    address.aNet = network;
    address.aNode = recipient;
    address.aSocket = 66;
    parts = (length + maxPayload - 1) / maxPayload;
    part = 1;
    first = 0;
    while (length > 0) {
        packet = ReservePacket();
        if (packet == (Packet *)-1)
            return -1;
        /* Assign a serial to each fragment. The part number starts at one
           and tells the receiver how to reassemble the original message. */
        packet->serial = nextSerial++;
        packet->source = sender;

        packet->fragments = parts;
        packet->part = part++;
        packet->flags = flags;
        packet->kind = kind;
        /* The word at byte 12 is 2 in 1.0 and 4 in 1.2. No reader
           in the game establishes what that word signifies. */
        packet->unknown12 = 2;
        packet->retryAt = TickCount() + retryTicks;
        packet->retryCount = retryLimit;
        packet->recipient = recipient;
        /* A broadcast tracks acknowledgments from each player separately. */
        if (recipient == broadcast) {
            packet->recipients = players;
            for (i = 0; i < maxPlayers; ++i)
                packet->acknowledged[i] = 0;
        } else
            packet->recipients = 1;
        if (length <= maxPayload)
            size = length;
        else
            size = maxPayload;
        length -= size;
        packet->length = size + sizeof(Fragment);
        BlockMove(data, packet->payload, size);
        packet->status = 1;
        --packet->busy;
        data += size;
        if (!first)
            first = packet->serial;
    }
    return first;
}

long SendMessage(unsigned char kind, unsigned char recipient,
                 void *data, short length, Boolean flag)
{
    unsigned char flags = 0;

    if (!flag)
        flags |= 128;
    return QueueMessage(kind, recipient, (Ptr)data, length, flags);
}

void ResetHandlers(void)
{
    handlerCount = 0;
}

/* Fill the vacant slot with the last active handler. The search order
   can change after a removal. */
void RemoveHandler(unsigned char kind)
{
    short i;

    for (i = 0; i < handlerCount; ++i) {
        if (handlers[i].kind == kind) {
            --handlerCount;
            handlers[i] = handlers[handlerCount];
            break;
        }
    }
}

/* Give pending packets up to 300 ticks to leave the queue.
   Clear the callback list before waiting. */
void DrainMessages(void)
{
    unsigned long deadline;

    ResetHandlers();
    deadline = TickCount() + drainTimeoutTicks;
    while (CountAvailablePackets() < packetCount && deadline > TickCount())
        ;
}

/* This version reuses the packet index while looking up a handler.
   After delivery the next packet pointer and index can disagree. */
void DispatchMessages(VBLTask *task)
{
    short i;
    Packet *packet;
    Fragment *message;

    task->vblCount = 10;
    packet = outbox;
    for (i = 0; i < packetCount; ++i, ++packet) {
        switch (packet->status) {
        case 0:
            break;
        case 1:
            message = (Fragment *)&packet->serial;
            for (i = 0; i < handlerCount; ++i) {
                if (handlers[i].kind == message->kind) {
                    handlers[i].receive((Ptr)message);
                    break;
                }
            }
            packet->status = 0;
            break;
        }
    }
}

void SetSessionValue(Ptr value)
{
    sessionValue = value;
}

/* Config timestamps the pending change. Main uses an absolute
   deadline, so a tick counter wrap can cause an early reset. */
void CheckConfigTimeout(void)
{
    if (configPending && configTick + 900 <= TickCount())
        ResetConfig();
}

/* Called from the application's event loop between messages. */
void ServiceIdle(void)
{
    ServiceSound();
    CheckConfigTimeout();
    ModelIdle();
}

/* Returning from the crossing must refresh the landmark view even
   though the model may still be at the same landmark. */
void RefreshLandmark(void)
{
    previousLandmark = displayGame->landmark - 1;
}

/* Insert commas from the right while writing a Pascal string. */
void FormatAmount(long value, Str255 text)
{
    short j, i;
    Str255 digits;

    NumToString(value, digits);
    text[0] = digits[0] + (digits[0] - 1) / 3;
    for (j = 1, i = 1; j <= text[0]; ++j, ++i) {
        text[j] = digits[i];
        if ((digits[0] - i) % 3 == 0 && digits[0] != i)
            text[++j] = ',';
    }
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

/* A local trail action sends a dated event to all wagons. The
   eight-byte message includes the original trailing alignment byte. */
void BroadcastTrailAction(unsigned char action, unsigned char detail)
{
    struct {
        unsigned short year;
        unsigned char month, day, event, action, detail;
    } message;

    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = 109;
    message.action = action;
    message.detail = detail;
    SendMessage(0, broadcast, &message, sizeof(message), false);
}

/* This notice returns to the trail without paying for the toll road. */
unsigned long NoTollMoney(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, -1, -1, -1, -1, 1);
        return DIALOG_RESOURCE(0x010a, 6191);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* A click checks all the wagons before starting travel. A timer
   switches the button to Time Out when the model starts moving. */
unsigned long ContinueAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(0x0108, 5710);
    case clickItem:
        if (CheckPartySupplies())
            QueueAction(TravelBlocked);
        else
            ResumeTravel(2, 0);
        break;
    case tickItem:
        if (displayGame->flags & 2)
            QueueAction(TimeOutAction);
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

void SendRoute(unsigned char route)
{
    SendModelCommand(5, route, 0);
}

/* A fork or a river needs a decision before travel can resume.
   On ordinary legs the current route stays in effect. */
void ResumeTravel(long action, long detail)
{
#pragma unused(detail)
    switch (action) {
    case 2:
        BroadcastTrailAction(2, 0);
        if (displayGame->milesLeft == 0) {
            if (displayGame->landmark == 6 || displayGame->landmark == 13
                || displayGame->landmark == 15) {
                QueueAction(ChooseRoute);
                break;
            }
            if (displayGame->milesLeft == 0 && (displayGame->landmark == kansasRiver
                || displayGame->landmark == bigBlueRiver || displayGame->landmark == greenRiver
                || displayGame->landmark == snakeRiver)) {
                QueueAction(RiverDialog);
                break;
            }
        }
        SendRoute(displayGame->routeChoice);
        if (displayGame->count != 1)
            OpenTrail();
        break;
    }
}

/* The third button takes a cutoff or sends the wagon downriver
   at The Dalles. The other choice there costs five dollars. */
unsigned long ChooseRoute(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    unsigned char route, destination;

    switch (event->kind) {
    case openItem:
        if (displayGame->landmark == 6)
            return DIALOG_RESOURCE(0x010a, 6270);
        else if (displayGame->landmark == 13)
            return DIALOG_RESOURCE(0x010a, 6280);
        else
            return DIALOG_RESOURCE(0x010a, 6281);
    case clickItem:
        route = displayGame->routeChoice;
        destination = displayGame->landmark + 2;
        if (event->detail.where.h == 3) {
            ++destination;
            if (displayGame->landmark == 6)
                route |= 1;
            else if (displayGame->landmark == 13)
                route |= 2;
            else {
                route |= 4;
                SendPartyEvent(broadcast, 10, 0, 0);
                BroadcastTrailAction(66, destination);
                OpenTrail();
                return 1;
            }
        } else if (displayGame->landmark == 15) {
            if (displayGame->records[displayGame->slots[localSlot]].cents < 500) {
                QueueAction(NoTollMoney);
                return 1;
            }
            game->records[game->slots[localSlot]].cents -= 500;
        }
        SendRoute(route);
        BroadcastTrailAction(66, destination);
        OpenTrail();
        break;
    }
    return 1;
}

/* Report the first wagon that cannot leave. The dialog template
   uses both capitalized and lowercase forms of the same subject. */
unsigned long TravelBlocked(ItemHandle item, ItemEvent *event)
{
    Str255 subject, lower, reason;
    short slot, index, message;
    Record *party;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            for (slot = 0; slot < displayGame->slotCount; ++slot) {
                index = displayGame->slots[slot];
                if (index != 255) {
                    party = &displayGame->records[index];
                    if (party->wagonFlags != 0 || !party->supplies[oxen]) {
                        /* The order here sets the display priority. Missing oxen or
                           a broken wagon take precedence over hunting and shopping. */
                        if (!party->supplies[oxen])
                            message = 1;
                        else if (party->wagonFlags & needOx)
                            message = 1;
                        else if (party->wagonFlags & needWheel)
                            message = 2;
                        else if (party->wagonFlags & needAxle)
                            message = 3;
                        else if (party->wagonFlags & needTongue)
                            message = 4;
                        else if (party->wagonFlags & wagonHunting)
                            message = 5;
                        else if (party->wagonFlags & wagonShopping)
                            message = 6;
                        else
                            message = 7;
                        GetIndString(lower, 1500, 2);
                        CopyString(lower, subject);
                        lower[1] = lower[1] >= 'A' && lower[1] <= 'Z'
                            ? lower[1] + ('a' - 'A') : lower[1];
                        GetIndString(reason, 3020, message);
                        ParamText(subject, lower, reason, 0);
                        break;
                    }
                }
            }
        } else
            SetDialogKeys(item, 1, 1, -1, -1, -1, -1, 1);
        return DIALOG_RESOURCE(0x010a, 6190);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* The moving wagon has a Time Out button until the model stops. */
unsigned long TimeOutAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(0x0108, 5700);
    case clickItem:
        PauseTravel(2, 0);
        break;
    case tickItem:
        if (!(displayGame->flags & 2))
            QueueAction(ContinueAction);
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* Confirmation sends the host a pause request and tells the other
   wagons about the trail action. */
void PauseTravel(long action, long detail)
{
#pragma unused(detail)
    switch (action) {
    case 2:
        SendModelCommand(4, 0, 0);
        BroadcastTrailAction(1, 0);
        break;
    }
    if (displayGame->count != 1)
        OpenTrail();
}

unsigned long ShowTrail(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data)
            SetItemHandler(item, 1, TrailAnimation, 0);
        return DIALOG_RESOURCE(0x0102, 5100);
    }
    return 0;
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

/* Format cents as a decimal amount. Callers supply the dollar sign. */
void FormatMoney(long cents, Str255 text)
{
    FormatAmount(cents / 100, text);
    text[++text[0]] = '.';
    text[++text[0]] = cents % 100 / 10 + '0';
    text[++text[0]] = cents % 10 + '0';
}

/* Replace the callback for a known kind without taking another slot. */
void PktAddFilter(unsigned char kind, void (*receive)(Ptr))
{
    short i;

    for (i = 0; i < handlerCount; ++i) {
        if (handlers[i].kind == kind) {
            handlers[i].receive = receive;
            return;
        }
    }
    if (handlerCount >= 12) {
        ReportError(-5000, filterRoutine);
        return;
    }
    handlers[handlerCount].receive = receive;
    handlers[handlerCount++].kind = kind;
}

pascal void AppendString(const unsigned char *suffix, Str255 text)
{
    EditString(text, text[0], 0, suffix);
}

/* Replace the first occurrence. In this version the unsigned position
   turns a failed search into 255, so the test below always succeeds. */
pascal Boolean ReplaceString(const unsigned char *key, Str255 text, const unsigned char *value)
{
    unsigned char position;

    position = FindString(key, text);
    if (position >= 0) {
        EditString(text, position, key[0], value);
        return true;
    }
    return false;
}

pascal void InsertString(const unsigned char *value, Str255 text, unsigned char position)
{
    EditString(text, position, 0, value);
}

/* Prefix the captain's name with the title from the trail labels. */
void LeaderName(Str255 text, unsigned char slot)
{
    text[0] = 0;
    if (slot == displayGame->captain)
        GetIndString(text, 3018, 10);
    AppendString(displayGame->leaderNames[slot], text);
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

void CheckAppleError(OSErr result)
{
#pragma unused(result)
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

/* Two of the eight palette slots are live colors. QuickDraw uses
   their original indices when applying each change to the device. */
void ReadTrailColors(void)
{
    RGBColor rgb;
    GDHandle previous;
    short i;

    if (qd.thePort != FrontWindow() || raftPaused)
        return;
    {
        previous = GetGDevice();
        SetGDevice(displayDevice);
        for (i = 0; i < 8; ++i) {
            Index2Color(226 + i, &rgb);
            trailColors[i].value = 226 + i;
            trailColors[i].rgb = rgb;
        }
        SetGDevice(previous);
    }
}

Boolean UpdateTrailColors(void)
{
    short landmark, month;
    short sky, ground, first, last;
    Boolean changed = false;
    GDHandle previous;

    if (qd.thePort != FrontWindow() || raftPaused)
        return changed;
    if (colorDisplay && displayDepth == 8) {
        landmark = savedGame->landmark;
        month = savedGame->month;
        switch (savedGame->weather) {
        case 0:
        case 1:
            sky = 3;
            break;
        case 2:
        case 3:
            sky = 1;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
            sky = 2;
        }
        /* Pixels in the scene use palette entry 7 for sky and 3 for
           ground. Change these entries without redrawing the image. */
        if (trailColors[7].rgb != trailColors[7 - sky].rgb) {
            trailColors[7].rgb = trailColors[7 - sky].rgb;
            changed = true;
        }
        if (savedGame->totalSnow)
            ground = 2;
        else {
            ground = 1;
            /* Snow overrides seasonal ground colors. Otherwise each stretch
               has an inclusive month range. The inverted range at landmark 4
               keeps the same ground color all year. */
            if (landmark == 4) {
                first = 99;
                last = -1;
            } else if (landmark < 5) {
                first = 4;
                last = 9;
            } else if (landmark < 13) {
                first = 4;
                last = 5;
            } else if (landmark == 13) {
                first = 4;
                last = 10;
            } else {
                first = 3;
                last = 10;
            }
            if (month >= first && month <= last)
                ground = 3;
        }
        if (trailColors[3].rgb != trailColors[3 - ground].rgb) {
            trailColors[3].rgb = trailColors[3 - ground].rgb;
            changed = true;
        }
        if (changed) {
            previous = GetGDevice();
            SetGDevice(displayDevice);
            SetEntries(-1, 7, trailColors);
            SetGDevice(previous);
        }
    }
    return changed;
}

/* Both strips wrap at the left edge and stop moving on arrival. */
void ScrollTrailGround(SpriteState *sprite)
{
    if (sprite->current.position.h >= 64)
        ShiftSprite(sprite, 0, -TRAIL_WIDTH(sprite) + 326 - sprite->current.position.h,
                    81 - sprite->current.position.v);
    if (AT_LANDMARK)
        sprite->moveDelay = 0;
    else {
        sprite->dx = displayGame->pace + 1;
        sprite->moveDelay = 1;
    }
}

/* Wrap the sky strip at its seam and stop it when the landmark reaches
   the arrival position. */
void ScrollTrailSky(SpriteState *sprite)
{
    if (sprite->current.position.h >= 64)
        ShiftSprite(sprite, 0, -TRAIL_WIDTH(sprite) + 326 - sprite->current.position.h,
                    32 - sprite->current.position.v);
    if (AT_LANDMARK)
        sprite->moveDelay = 0;
    else
        sprite->moveDelay = 3 - displayGame->pace;
}

void AnimateTrailWagon(SpriteState *sprite)
{
    if (AT_LANDMARK)
        sprite->frameDelay = 0;
    else
        sprite->frameDelay = 3 - displayGame->pace;
}

/* Estimate ticks per frame from the elapsed time, clipping unusually
   slow frames. The landmark slides toward the wagon as miles fall. */
void AdvanceLandmark(SpriteState *sprite)
{
    long distance, x, frames, interval;
    short y;

    ++trailFrameCount;
    if (!trailTicks) {
        interval = trailTicks = 5;
        lastTrailTick = TickCount();
    } else {
        distance = TickCount() - lastTrailTick;
        if (distance > 15)
            distance = 15;
        trailTicks += distance;
        interval = trailTicks / trailFrameCount;
        lastTrailTick = TickCount();
    }
    frames = (displayGame->ticksPerDay * 60) / interval;
    /* A jump in miles remaining starts a new leg. Place the right
       edge of the new picture three pixels per mile from x = 254. */
    if (savedGame->milesLeft > trailMiles) {
        SetSpriteFrame(sprite, trailSceneFrames[savedGame->landmark + 1] + 7);
        x = 254 - (savedGame->milesLeft * 3 + TRAIL_WIDTH(sprite));
        y = (35 - TRAIL_HEIGHT(sprite)) / 2;
        ShiftSprite(sprite, 0, x - sprite->current.position.h,
                    y + 46 - sprite->current.position.v);
        lastLandmarkX = -999;
    }
    if (savedGame->milesLeft != trailMiles) {
        x = 254 - ((savedGame->milesLeft - savedGame->milesToday / 2) * 3 + TRAIL_WIDTH(sprite));
        distance = x - sprite->current.position.h;
        if (distance <= 0)
            distance = (displayGame->pace * 10 + 20) * 3;
        /* Skip interpolation on large jumps, but still limit the move
           to 70 pixels. */
        if (distance > 175)
            frames = 0;
        if (distance > 70)
            distance = 70;
        trailMiles = savedGame->milesLeft;
        ShiftSprite(sprite, frames, distance, 0);
    }
    MoveSprite(sprite);
    distance = TRAIL_WIDTH(sprite);
    if (sprite->current.position.h < lastLandmarkX) {
        sprite->current.position.h = lastLandmarkX + 5;
        sprite->current.destination.left = lastLandmarkX;
        sprite->current.destination.right = lastLandmarkX + distance;
    }
    if (sprite->current.position.h > 254 - distance) {
        sprite->current.position.h = 254 - distance;
        sprite->current.destination.left = 254 - distance;
        sprite->current.destination.right = sprite->current.destination.left + distance;
    }
    lastLandmarkX = sprite->current.position.h;
}

/* The frame list contains the backdrop, two scrolling strips, wagon
   frames and one image for each kind of landmark. */
unsigned long TrailAnimation(ItemHandle item, ItemEvent *event)
{
    ItemEvent redraw;
    Rect bounds;
    short paused, x, flagged, y, repaint, scrollX, frame;
    SpriteState *sprite;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            if (colorDisplay)
                ReadTrailColors();
            StartTimer(item, 0);
            trailFrames = (SpriteFrame *)NewPtr(22 * sizeof(SpriteFrame));
            trailImages = OpenImages(5100, 15100, 0, 22, displayDepth);
            LoadFrames(trailImages, trailFrames, 0, 22, true);
            bounds = (**item).bounds;
            InitAnimator(&trailAnimator, &bounds, 0, displayDepth, displayDevice);
            trailPace = displayGame->pace;

            /* Animate the wagon in place. The two strips below supply the
               illusion of forward motion. */
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 3, 3, 6, AnimateTrailWagon);
            ShiftSprite(sprite, 0, 256 - sprite->current.position.h, 54 - sprite->current.position.v);
            sprite->frameDelay = 3 - trailPace;
            ShowSprite(sprite);

            trailMiles = -1;
            trailFrameCount = trailTicks = 0;
            frame = trailSceneFrames[savedGame->landmark + 1] + 7;
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            trailLandmark = sprite;
            SetFrameRange(sprite, 8, frame, 21, AdvanceLandmark);
            /* Place the right edge of the next landmark three pixels farther
               left for each mile still to travel. */
            x = savedGame->milesLeft * 3 + TRAIL_WIDTH(sprite);
            y = (35 - TRAIL_HEIGHT(sprite)) / 2;
            flagged = CountFlags(displayGame, -1, 0, 2);
            /* The second suppression test is always false here. */
            paused = 0;
            sprite->moveDelay = 1;
            if (savedGame->landmark < 0 || paused || flagged)
                x = 1000;
            ShiftSprite(sprite, 0, 254 - x - sprite->current.position.h,
                        y + 46 - sprite->current.position.v);
            ShowSprite(sprite);

            /* Pace changes how far the ground moves per step and how often
               the sky moves one pixel. */
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 2, 2, 2, ScrollTrailGround);
            scrollX = -TRAIL_WIDTH(sprite) + 326;
            ShiftSprite(sprite, 0, scrollX - sprite->current.position.h, 81 - sprite->current.position.v);
            sprite->moveDelay = 1;
            sprite->dx = trailPace + 1;
            ShowSprite(sprite);

            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 1, 1, 1, ScrollTrailSky);
            scrollX = -TRAIL_WIDTH(sprite) + 326;
            sprite->moveDelay = 3 - displayGame->pace;
            sprite->dx = 1;
            ShiftSprite(sprite, 0, scrollX - sprite->current.position.h, 32 - sprite->current.position.v);
            ShowSprite(sprite);

            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 0, 0, 0, 0);
            ShiftSprite(sprite, 0, 64 - sprite->current.position.h, 9 - sprite->current.position.v);
            ShowSprite(sprite);
        }
        break;
    case tickItem:
        if (!(**item).suspendCount && UpdateTrailColors())
            ResetSurface(&trailAnimator, displayDepth, displayDevice);
        if (savedGame->flags == 3 && TickCount() >= nextTrailStep) {
            nextTrailStep = TickCount() + 3;
            StepAnimator(&trailAnimator, 0, true, !(**item).suspendCount);
        }
        break;
    case drawItem:
        repaint = event->detail.where.h;
        if (repaint) {
            redraw.kind = closeItem;
            TrailAnimation(item, &redraw);
            redraw.kind = openItem;
            TrailAnimation(item, &redraw);
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&trailAnimator, &bounds, false, true);
        break;
    case closeItem:
        CloseAnimator(&trailAnimator);
        DisposeImages(trailImages);
        DisposPtr((Ptr)trailFrames);
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Allow the current sound up to three seconds to finish before opening
   another dialog. */
void EndDialogInteraction(void)
{
    unsigned long limit = TickCount() + 180;
    while (soundChannel && soundChannel->userInfo) {
        if (TickCount() < limit)
            ServiceSound();
        else
            StopEffect();
    }
}

/* Install the message and center the shared alert template before
   choosing the alert style. */
void PrepareAlert(Str255 text)
{
    Handle alert;
    Rect *bounds;

    EndDialogInteraction();
    ParamText(text, 0, 0, 0);
    alert = GetResource('ALRT', 2003);
    if (!alert)
        ReportError(ResError(), getAlertError);
    HLock(alert);
    bounds = (Rect *)*alert;
    CenterDialogBounds(bounds);
    HUnlock(alert);
}

void CautionMessage(Str255 text)
{
    PrepareAlert(text);
    CautionAlert(2003, 0);
}

void ShowNote(Str255 text)
{
    PrepareAlert(text);
    NoteAlert(2003, 0);
}

void ShowWarning(Str255 text)
{
    PrepareAlert(text);
    StopAlert(2003, 0);
}

void CenterDialog(DialogPtr dialog)
{
    Rect bounds;

    bounds = dialog->portRect;
    CenterDialogBounds(&bounds);
    MoveWindow(dialog, bounds.left, bounds.top, false);
}

/* Run the modal dialog here, then restore the caller's drawing port. */
short ShowCenteredDialog(short number)
{
    short item;
    GrafPtr saved;
    DialogPtr dialog;

    EndDialogInteraction();
    dialog = GetNewDialog(number, 0, (WindowPtr)-1);
    if (!dialog)
        ReportError(ResError(), centeredAlertError);
    else {
        GetPort(&saved);
        SetPort(dialog);
        CenterDialog(dialog);
        SetDefaultButton(dialog, 1, 2);
        ShowWindow(dialog);
        ModalDialog(0, &item);
        SetPort(saved);
        DisposDialog(dialog);
    }
    return item;
}

/* Prefer the game window. If any part would lie outside the desktop,
   center below the menu bar on the main screen. */
void CenterDialogBounds(Rect *bounds)
{
    Rect window;
    Point size;
    GrafPtr saved;
    RgnHandle outside;

    if (trailPort) {
        window = trailPort->portRect;
        GetPort(&saved);
        SetPort(trailPort);
        LocalToGlobal((Point *)&window.top);
        LocalToGlobal((Point *)&window.bottom);
        SetPort(saved);
    } else
        window = qd.screenBits.bounds;
    size = RectSize(bounds);
    bounds->left = window.left + (window.right - window.left - size.h) / 2;
    bounds->top = window.top + (window.bottom - window.top - size.v) / 2;
    bounds->right = bounds->left + size.h;
    bounds->bottom = bounds->top + size.v;
    outside = NewRgn();
    RectRgn(outside, bounds);
    DiffRgn(outside, *desktopRegion, outside);
    if (!EmptyRgn(outside)) {
        bounds->left = (qd.screenBits.bounds.right - size.h) / 2;
        bounds->right = bounds->left + size.h;
        bounds->top = 20 + (qd.screenBits.bounds.bottom - 20 - size.v) / 2;
        bounds->bottom = bounds->top + size.v;
    }
    DisposeRgn(outside);
}

/* Create and center the dialog. Its caller runs the interaction and
   owns the window. */
DialogPtr OpenDialog(short number)
{
    DialogPtr dialog;

    EndDialogInteraction();
    dialog = GetNewDialog(number, 0, (WindowPtr)-1);
    if (!dialog)
        ReportError(ResError(), openModalError);
    CenterDialog(dialog);
    ShowWindow(dialog);
    return dialog;
}

/* Strip padding from both ends of a Pascal string, including the all-
   spaces case. */
pascal void TrimSpaces(Str255 text)
{
    Str255 trimmed;
    short last, first, length, i;

    if (text[0] != 0) {
        for (first = 1; first <= text[0]; first++)
            if (text[first] != ' ')
                break;
        if (first > text[0])
            CopyString(emptyTrimmed, text);
        else {
            for (last = text[0]; last > first; last--)
                if (text[last] != ' ')
                    break;
            if (last == first) {
                text[0] = 1;
                text[1] = text[first];
            } else {
                length = (last - first) + 1;
                for (i = 1; i <= length; i++)
                    trimmed[i] = text[first++];
                trimmed[0] = length;
                CopyString(trimmed, text);
            }
        }
    }
}

/* Record the model slot behind each visible row, optionally filtering
   on outstanding requests or excluding the local party. */
short FillWagonList(ListHandle list, short flags, short *slots)
{
    Cell cell;
    short omitLocal;
    unsigned short requestsOnly;
    unsigned char index, remaining;
    short n, i;

    requestsOnly = flags & 1;
    omitLocal = flags & 2;
    remaining = displayGame->count;
    cell.v = cell.h = 0;
    i = 0;
    n = 0;
    do {
        index = displayGame->slots[i];
        slots[n] = -1;
        if ((unsigned char)index != 255) {
            if (!requestsOnly || (requestsOnly && displayGame->records[index].requestedItem != 255)) {
                if (!(omitLocal && i == localSlot)) {
                    slots[n] = i;
                    ++n;
                    if (list) {
                        LAddRow(1, cell.v, list);
                        LSetCell(displayGame->leaderNames[i] + 1, displayGame->leaderNames[i][0], cell, list);
                    }
                    ++cell.v;
                }
            }
            --remaining;
        }
        ++i;
    } while (remaining && i < displayGame->slotCount && i < maxRecords);
    remaining = cell.v;
    if (remaining && list) {
        cell.v = 0;
        LSetSelect(true, cell, list);
    }
    return remaining;
}

/* Clear the host and wagon assignments in the display copy before
   restoring the menus. */
void EndSession(void)
{
    short i;
    MenuHandle menu;

    SetSessionValue(0);
    players = 0;
    game->flags = 0;
    displayGame->flags = 0;
    displayGame->captain = 255;
    displayGame->host = 255;

    for (i = 0; i < maxRecords; i++) {
        displayGame->slots[i] = 255;
        displayGame->records[i].recipient = 255;
    }
    sessionState = 0;
    menu = GetMHandle(1001);
    DisableItem(menu, 6);
    DisableItem(menu, 2);
    EnableItem(menu, 1);
    menu = GetMHandle(1003);
    EnableItem(menu, 1);
    ClearAppleAction();
    QueueAction(TitleDialog);
}

void LoadControlImages(void)
{
    if (!controlImages) {
        controlImages = OpenImages(129, 10129, 0, 2, displayDepth > 4 ? 4 : displayDepth);
        KeepImages(controlImages, 0, 2);
    }
}

void ReleaseControlImages(void)
{
    DisposeImages(controlImages);
    controlImages = 0;
}

/* Give queued messages time to drain before removing the timer, closing
   the socket and freeing the buffers. */
void StopPackets(void)
{
    if (outbox)
        DrainMessages();
    if (packetClock) {
        VRemove((QElemPtr)&packetClock->task);
        DisposPtr((Ptr)packetClock);
    }
    if (socketOpen) {
        socketInfo.DDP.socket = 66;
        PCloseSkt(&socketInfo, false);
    }
    if (receiveArea)
        DisposPtr(receiveArea);
    if (sendArea)
        DisposPtr(sendArea);
    if (outbox)
        DisposPtr((Ptr)outbox);
}

void _DataInit(void);

/* Bring the persistent segments into memory first. The initialization
   and journal setup segments can be released as soon as they return. */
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

/* The color version is optional. Keep the black and white icon
   resident for as long as the button needs it. */
void LoadButtonIcon(IconInfoHandle info)
{
    if (info) {
        if (displayDepth > 1 && !(**info).color)
            (**info).color = GetCIcon((**info).iconID);
        if (!(**info).color && !(**info).mono) {
            (**info).mono = GetResource('ICON', (**info).iconID);
            HNoPurge((**info).mono);
        }
    }
}

/* The pressed face moves the icon four pixels to the right. States
   254 and 255 draw the raised face without the normal icon. */
void DrawButtonIcon(ItemHandle item, unsigned char state)
{
    BitMap map;
    Rect icon, face;
    IconInfoHandle info;
    Handle mono;
    short frame;

    info = (IconInfoHandle)(**item).data;
    IconBounds(item, &face);
    if (!state || (unsigned long)state >= 254) {
        frame = 0;
        icon.left = face.left + 4;
    } else {
        frame = 1;
        icon.left = face.left + 8;
    }
    DrawImage(controlImages, frame, &face, 0);
    if ((unsigned long)state < 254) {
        icon.top = face.top + 7;
        icon.bottom = icon.top + 32;
        icon.right = icon.left + 32;
        mono = (**info).mono;
        if ((**info).color)
            PlotCIcon(&icon, (**info).color);
        else if (mono) {
            HLock(mono);
            map.baseAddr = *mono;
            map.rowBytes = 4;
            map.bounds.left = map.bounds.top = 0;
            map.bounds.right = map.bounds.bottom = 32;
            CopyBits(&map, &qd.thePort->portBits, &map.bounds, &icon, srcOr, 0);
            HUnlock(mono);
        }
    }
}

/* States 254 and 255 suppress mouse tracking. Restore the raised
   image after the mouse is released inside the control. */
Boolean TrackButtonIcon(ItemHandle item)
{
    Point mouse;
    Rect bounds;
    Boolean down, inside;
    if ((**(IconInfoHandle)(**item).data).state < 254) {
        IconBounds(item, &bounds);
        down = true;
        DrawButtonIcon(item, down);
        while (StillDown()) {
            CheckTimers();
            GetMouse(&mouse);
            inside = PtInRect(mouse, &(**item).bounds);
            if ((inside && !down) || (!inside && down)) {
                DrawButtonIcon(item, inside);
                down = inside;
            }
        }
        if (down)
            DrawButtonIcon(item, !down);
        return down;
    }
    return false;
}

/* The caption is drawn bottom up, a line at a time. */
void DrawButtonText(ItemHandle item)
{
    short end, length, lineHeight, y;
    Rect bounds;
    ItemStyle previous;
    FontInfo font;
    IconInfoHandle info;
    unsigned char state;
    unsigned char *text;

    bounds = (**item).bounds;
    info = (IconInfoHandle)(**item).data;
    state = (**info).state;
    HLock((Handle)info);
    text = (**info).text;
    if (text[0]) {
        UseItemStyle(item, &previous);
        bounds.left += 47;
        if (bounds.left < bounds.right) {
            GetFontInfo(&font);
            lineHeight = font.ascent + font.descent + font.leading;
            y = ((bounds.bottom - bounds.top) - CountLines(text) * lineHeight) / 2;
            y = bounds.bottom - y - font.leading - font.descent;
            end = text[0];
            do {
                MoveTo(bounds.left, y);
                length = PreviousLine(text, &end);
                DrawText(text, end + 2, length);
                y -= lineHeight;
            } while (end >= 0);
            if (state == 255) {
                PenPat(&qd.gray);
                PenMode(patBic);
                PaintRect(&bounds);
                PenNormal();
            }
        }
        UseItemStyle(0, &previous);
    }
    HUnlock((Handle)info);
}

/* The face and caption have independent redraw requests, for example
   during a press. */
void DrawIconButton(ItemHandle item, Boolean icon, Boolean text)
{
    IconInfoHandle info;
    Rect bounds;

    bounds = (**item).bounds;
    info = (IconInfoHandle)(**item).data;
    if (icon)
        DrawButtonIcon(item, (**info).state);
    if (text)
        DrawButtonText(item);
}

/* Keep the loaded icon until the resource ID changes. Hidden items can
   wait for the next redraw. */
void SetButtonIcon(ItemHandle item, short index, short iconID, Boolean draw)
{
    IconInfoHandle info;
    Rect bounds;

    if (item) {
        item = FindItem(item, index);
        if (item) {
            info = (IconInfoHandle)(**item).data;
            if (info && (**info).iconID != iconID) {
                ReleaseIcons(info);
                (**info).iconID = iconID;
                LoadButtonIcon(info);
                if (!(**item).suspendCount) {
                    if (draw)
                        DrawIconButton(item, true, false);
                    else {
                        IconBounds(item, &bounds);
                        InvalRect(&bounds);
                    }
                }
            }
        }
    }
}

/* A CNTL procedure ID combines a control definition and a four-bit
   variation. Only CDEF 10, variation zero, uses these icon buttons. */
unsigned long CustomControl(ItemHandle item, ItemEvent *event)
{
    IconInfoHandle info;
    ButtonTemplateHandle control;
    short depth;

    info = (IconInfoHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!info) {
            control = (ButtonTemplateHandle)GetResource('CNTL', event->detail.where.h);
            if (control) {
                if ((**control).procedure != (10 << 4))
                    return 0;
                (**item).handle = CustomControl;
                info = (IconInfoHandle)NewHandleClear(sizeof(IconInfo));
                (**item).data = (Handle)info;
                HLock((Handle)control);
                SetIconText(info, (**control).text);
                (**info).iconID = (**control).iconID;
                LoadButtonIcon(info);
                if (!(**control).visible)
                    ++(**item).suspendCount;
                HUnlock((Handle)control);
            }
        }
        break;
    case clickItem:
        return TrackButtonIcon(item);
    case drawItem:
        depth = event->detail.where.h;
        if (depth) {
            if (depth > 4)
                depth = 4;
            SetImageDepth(controlImages, depth);
            LoadButtonIcon(info);
        }
        DrawIconButton(item, true, true);
        break;
    case closeItem:
        ReleaseIcons(info);
        DisposHandle((Handle)info);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The protocol transmits ten bytes even though this request sets
   only the first three. The original leaves the tail untouched. */
void SendRestDays(unsigned char days)
{
    struct {
        unsigned char kind, slot, days, unused[5];
    } message;

    message.kind = 3;
    message.slot = localSlot;
    message.days = days;
    SendMessage(2, displayGame->host, &message, sizeof(message), true);
}

/* Only confirmation sends a rest request. Both choices return to the
   trail. */
void RequestRest(long action, long days)
{
    switch (action) {
    case 2:
        BroadcastTrailAction(4, days);
        SendRestDays(days);
        break;
    }
    OpenTrail();
}

/* After the warning, send the player back to the rest dialog to enter a
   different duration. */
unsigned long InvalidRestDays(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
            SetItemAlignment(item, 2, 1);
        }
        return DIALOG_RESOURCE(0x0103, 5221);
    case clickItem:
        RestoreDialogKeys();
        QueueAction(RestDialog);
        break;
    }
    return 1;
}

/* Rest accepts exactly one digit, from one through nine. */
unsigned long RestDialog(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short days;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 2, 2, 1, 1, 1, 0, 0);
        return DIALOG_RESOURCE(0x0103, 5220);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            ItemText(item, 4, text);
            if (text[0] == 1 && text[1] >= '1' && text[1] <= '9') {
                days = text[1] - '0';
                RequestRest(2, (unsigned char)days);
            } else
                QueueAction(InvalidRestDays);
            break;
        case 2:
            OpenTrail();
            break;
        }
        return 1;
    }
    return 0;
}

unsigned char centeredAlertError[16] = "\pDCenteredAlert";

unsigned char openModalError[18] = "\pOpenModalDialog";

short trailSceneFrames[trailStopCount] = {
    0, 13, 13, 1, 2, 3, 4, 5, 6, 13, 7, 8, 13, 9, 10, 11, 12, 14
};
