#ifndef MAIN_H
#define MAIN_H

/* Main keeps the event loop, packet delivery and trail display in memory.
   The sound queue shares the segment and lives in sound.c.
   Its other procedures share these declarations across translation units. */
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

signed char localSlot;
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
void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemAlignment(ItemHandle item, short index, short value);

pascal void NumToString(long number, Str255 text);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
unsigned long RiverDialog(ItemHandle, ItemEvent *);

short displayDepth;

GDHandle displayDevice;
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);

short previousLandmark;
void FormatAmount(long value, Str255 text);
pascal void AppendString(const unsigned char *suffix, Str255 text);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
unsigned long ShowStatus(ItemHandle item, ItemEvent *event);
void SetImageDepth(ImageListHandle list, short requested);
void KeepImages(ImageListHandle list, short start, short count);
void DrawImage(ImageListHandle list, short index, const Rect *area, short mode);

short mapMiles;

short arrivedLandmark;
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

unsigned char filterRoutine[14];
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

unsigned char articleText[6];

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

unsigned char emptyTrimmed[2];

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

unsigned char getAlertError[10];

unsigned char diskReadError[12];

unsigned char diskWriteError[12];

/* QuickDraw's desktop region handle (SysEqu.h, GrayRgn). */
#define desktopRegion ((RgnHandle *)0x09ee)

enum { resumeFlag = 1 };
void InitJournal(void);

void _DataInit(void);

#endif
