/* The Guide Book, map, status panels and wagon controls in the
   Macintosh diskette game. Menu and Finder file handling is in files.c. */
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <TextEdit.h>
#include <Files.h>
#include <Lists.h>
#include <StandardFile.h>
#include <Fonts.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>
#include "items.h"
#include "wagon.h"
#include "config.h"

short CompareNames(const unsigned char *left, const unsigned char *right);
void DrawAmount(const unsigned char *text, short left, short baseline);

ItemHandle FindItem(ItemHandle item, short index);
void SuspendIndexedItem(ItemHandle item, short index);
void CopyModel(Model *model, Model *copy);
short GameRandom(short limit);
enum { healthyMember = 255 };
void ItemText(ItemHandle item, short index, Str255 text);
void GetWordString(short id, short index, Handle *text, short *length);

Model *game;
Model *displayGame;
enum { maxPlayers = maxRecords, broadcast = 255 };
unsigned char sender;
long SendMessage(unsigned char kind, unsigned char recipient, void *data, short length, Boolean flag);

typedef struct {
    unsigned short year;
    unsigned char month, day, event, detail;
} DatedEvent;
void SendPartyEvent(unsigned char recipient, unsigned char kind, unsigned char detail, unsigned char first);

enum { safe, swamped, tipped, stuckInMud, wetSupplies };

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[5], unused;
} Crossing;
signed char localSlot;
short crossingResult;
void RiverLosses(void);
void SendCrossingLosses(void);

unsigned short supplyLimits[supplyCount];
void SendModelCommand(unsigned char command, unsigned char detail, long value);
short deathNotice;
long modelUpdates;

typedef struct {
    unsigned char command, slot;
    short items[supplyCount];
    long cents;
} Purchase;
enum { cash = supplyCount, noItem };
enum { dealReady = 1, missingOffer, missingPayment, noRoomForPayment, noRoomForOffer };

void LeaveLobby(void);
TEHandle modelText;
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
void ReportError(short code, const unsigned char *routine);
void EndSession(void);
void OpenTrail(void);
short SaveJourney(void);
void QuitApplication(void);
short sessionState;
Model *savedGame;
short crossingActive;
void BeginRafting(void);
void EnterLobby(void);
unsigned long TitleDialog(ItemHandle, ItemEvent *);
unsigned long BuySupplies(ItemHandle, ItemEvent *);
unsigned long RiverDialog(ItemHandle, ItemEvent *);
Boolean colorDisplay;

void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemFace(ItemHandle item, short index, short value);
void SetItemSize(ItemHandle item, short index, short value);
void SetItemAlignment(ItemHandle item, short index, short value);

ItemStyle helpStyle;
ItemStyle lossStyle;
pascal void NumToString(long number, Str255 text);
void ClearDialogKeys(void);
unsigned long DrawCrossingLosses(ItemHandle item, ItemEvent *event);

short displayDepth;
GDHandle displayDevice;
void StopEffect(void);
void QueueEffect(short id);
void RefreshLandmark(void);
Boolean crossingDamage, crossingReported;
unsigned long reportInterval, reportRemaining;
void FormatAmount(long value, Str255 text);
void DrawStatusHeading(const unsigned char *text, short baseline, short width);
void DrawStatusLabel(short index, short baseline);
short displayedTemperature;
RGBColor thermometerColor;
unsigned long DrawThermometer(ItemHandle item, ItemEvent *event);
pascal void AppendString(const unsigned char *suffix, Str255 text);
unsigned char statusBlink, statusSerial;
void DrawStatus(ItemHandle item, Boolean full);
unsigned long MonitorStatus(ItemHandle item, ItemEvent *event);
short deathDelay;
unsigned long DeathAction(ItemHandle item, ItemEvent *event);
void SetItemPicture(ItemHandle item, short index, short monoID, short colorID, short frame, short depth, Boolean now);
unsigned long DisplayPicture(ItemHandle item, ItemEvent *event);
void BroadcastTrailAction(unsigned char action, unsigned char detail);
unsigned long ShowTrail(ItemHandle item, ItemEvent *event);

unsigned long ChoosePace(ItemHandle item, ItemEvent *event);
unsigned long SamePace(ItemHandle item, ItemEvent *event);
unsigned long PaceHelp(ItemHandle item, ItemEvent *event);
void ChangePace(long action, long pace);
unsigned long ChooseRations(ItemHandle item, ItemEvent *event);
unsigned long SameRations(ItemHandle item, ItemEvent *event);
unsigned long RationsHelp(ItemHandle item, ItemEvent *event);
void ChangeRations(unsigned char rations);

/* The diskette reserves four names here. ShowPartyHealth also
   writes a fifth when the party is full, reaching the first empty
   dialog strings used for addressing wagon messages. */
Str15 statusNames[4];
unsigned long TalkToTraveler(ItemHandle item, ItemEvent *event);
unsigned long TalkOptions(ItemHandle item, ItemEvent *event);
void FormatMoney(long cents, Str255 text);
unsigned short statusSlot, statusHealth, statusMembers;
unsigned short memberConditions[5];
unsigned char nameDash[4];
short refreshWagon, statusOccupation;
long statusMoney;
unsigned short statusSupplies[supplyCount];
unsigned char supplySpaces[6];
void DrawOccupation(ItemHandle item);
unsigned long ShowOccupation(ItemHandle item, ItemEvent *event);
void DrawPartyHealth(ItemHandle item);
unsigned long ShowPartyHealth(ItemHandle item, ItemEvent *event);
void DrawSupplies(ItemHandle item);
unsigned long ShowSupplies(ItemHandle item, ItemEvent *event);

/* The same row-to-slot table is used when building wagon lists. */
short talkSlots[];
unsigned long TalkToWagon(ItemHandle item, ItemEvent *event);
unsigned long WriteToWagons(ItemHandle item, ItemEvent *event);
unsigned long OccupationHelp(ItemHandle item, ItemEvent *event);

void InitJournal(void);
short activityDepth;
short exportVolume;
void ExportMessages(TEHandle edit);
void CloseFile(short *file);
short OpenExport(StringPtr name, short *file);
short WriteExport(short file, Ptr data, unsigned short length);
pascal Boolean ReplaceString(const unsigned char *key, Str255 text, const unsigned char *value);

typedef struct {
    unsigned char kind, first, second, items;
    long requested, payment;
} TradeNotice;
short resumedJournal;
void RestoreDialogKeys(void);
void SetDialogKeys(ItemHandle item, short button, short accept, short cancelItem, short restrictEntry, short digits, short fields, short mode);
unsigned long StoreHelp(ItemHandle item, ItemEvent *event);
unsigned short basePrices[supplyCount];
pascal void StringToNum(const unsigned char *text, long *number);
unsigned long PatternItem(ItemHandle item, ItemEvent *event);
void SetItemText(ItemHandle item, short index, Str255 text);
void SelectItemText(ItemHandle item, short index, short start, short end);
unsigned long RadioUPanel(ItemHandle item, ItemEvent *event);
unsigned long WagonList(ItemHandle item, ItemEvent *event);

Record raftParty;
Crossing raftDamage;
Boolean raftDrowned[5];
unsigned long RaftDialog(ItemHandle item, ItemEvent *event);
unsigned long RaftLanding(ItemHandle item, ItemEvent *event);
Boolean raftPaused;

ScoreList legends;
short scoreCategory;
void LoadScores(short category, ScoreList *list);
void LockScores(void);
void RefreshScores(short category, ScoreList *list);
void WriteScores(short category, ScoreList *list);
void UnlockScores(void);
short FindScore(const unsigned char *name, long score);
void DeleteScore(short rank);
short QualifyingRank(long score);

OSType documentType;
short LoadJourney(void);

long fastColorTick, slowColorTick;
RGBColor blackColorValue;
ColorSpec pictureColors[18];

unsigned char pageNumberSpace[4];
unsigned char pageTotalSuffix[8];
short pageNumber;
#define lastGuidePage 61U
short selectedPage;
void SaveGameColors(void);
unsigned long NoticeAction(ItemHandle item, ItemEvent *event);
unsigned long TrailDialog(ItemHandle item, ItemEvent *event);
unsigned long PageIndex(ItemHandle item, ItemEvent *event);
unsigned long DrawPageNumber(ItemHandle item, ItemEvent *event);
unsigned long DrawPageText(ItemHandle item, ItemEvent *event);
unsigned long DrawPageTitle(ItemHandle item, ItemEvent *event);
void ChoosePage(void);

unsigned char exportResourceError[16];
unsigned char exportPrompt[16];
unsigned char logName[12];
short exportFile;

signed char transferStatus;

typedef struct {
    unsigned char sender, count, phase;
    Str15 gameName;
    unsigned char status[maxPlayers];
    Str15 leaders[maxPlayers];
} RestoredSession;
unsigned long lastModelTime;
short restoreCount;
unsigned char restorePhase;
unsigned char restoreSlots[maxPlayers];
short restoreRow;
ListHandle restoreList;
Ptr restoreData, restoreNames, restoreGame;
short resumeSingle;
RestoredSession *restore;
void ClearTransfer(void);
void CancelRestore(void);
void ConfirmExit(long state, long message);
unsigned long SaveBeforeExit(ItemHandle item, ItemEvent *event);
unsigned long SaveBeforeQuit(ItemHandle item, ItemEvent *event);
void ConfirmQuit(long state, long message);
unsigned long SaveAfterTravel(ItemHandle item, ItemEvent *event);
void ResumeJourney(void);
void PrepareRestore(void);
short FillRestoreList(ListHandle list, unsigned char *slots, short *selection);
unsigned long ChooseRestoredWagon(ItemHandle item, ItemEvent *event);

/* A trade has a requested item and a price, each with its own units. */
unsigned short wantedItem;
long wantedQuantity;
unsigned short priceItem;
long priceQuantity;
short skipTrade;
short noTrade;
short tradeOpen;
unsigned char wantedUnitKey[4] = "\p^1";
unsigned char wantedUnitSpace[6] = "\p ^1";
unsigned char wantedAmountKey[4] = "\p^0";
unsigned char priceUnitKey[4] = "\p^3";
unsigned char priceUnitSpace[6] = "\p ^3";
unsigned char priceAmountKey[4] = "\p^2";
unsigned char recipientCount;
unsigned char recipients[maxRecords];
ListHandle talkList;
short talkRows;
short speaker = 1;
void SetupTrade(void);
unsigned long TradeRefused(ItemHandle item, ItemEvent *event);

typedef struct {
    unsigned short year;
    unsigned char month, day;
    TradeNotice notice;
} DatedTrade;

unsigned long TradeAction(ItemHandle item, ItemEvent *event);
unsigned long RequestTrade(ItemHandle item, ItemEvent *event);
void CenterDialogBounds(Rect *bounds);
short FillWagonList(ListHandle list, short flags, short *slots);

#pragma segment Main2

/* The model supplies the distances in miles. Map steps use a
   separate table with the same pair of routes for each leg. */
typedef struct {
    unsigned short direct, alternate;
} LegLength;
LegLength legMiles[], mapSteps[];

/* The trail is drawn with eight HVof resources. Each pair of signed
   bytes moves a two-pixel square one step from its previous position.
   The alternate counts include the legs on either side of a shortcut. */
typedef struct {
    signed char h, v;
} MapStep;
typedef MapStep **MapPath;

enum { firstStretch, greenRiverCutoff, fortBridgerRoute, middleStretch, dallesCutoff, fortWallaWallaRoute, finalAlternate, finalNormal };

MapPath mapPaths[8];

/* Eighteen stops give seventeen legs. Both tables occupy the space
   for eighteen pairs before the next table in the A5 image. The final
   pair stays zero and the route calculations stop at index 16. */
enum { trailStopCount = 18 };

void DrawMapPath(short path, Rect *marker);
short MapLegSteps(short leg);
void MapProgress(short before, short end, short *count, short *length, short path);

/* The two independent nine-color bands change every six and two
   ticks. Only update the hardware when at least one band advances. */
void CyclePictureColors(void)
{
    GDHandle saved;
    short i;
    long now;
    RGBColor first;

    if (qd.thePort != FrontWindow() || raftPaused)
        return;
    if (colorDisplay && displayDepth == 8) {
        /* MPW compares all three components of the RGBColor. */
        if (pictureColors[0].rgb == blackColorValue)
            SaveGameColors();
        saved = GetGDevice();
        SetGDevice(displayDevice);
        now = TickCount();
        if (now >= slowColorTick) {
            first = pictureColors[0].rgb;
            for (i = 1; i < 9; ++i)
                pictureColors[i - 1].rgb = pictureColors[i].rgb;
            pictureColors[8].rgb = first;
            SetEntries(-1, 8, pictureColors);
            slowColorTick = TickCount() + 6;
        }
        now = TickCount();
        if (now >= fastColorTick) {
            first = pictureColors[9].rgb;
            for (i = 10; i < 18; ++i)
                pictureColors[i - 1].rgb = pictureColors[i].rgb;
            pictureColors[17].rgb = first;
            SetEntries(-1, 17, pictureColors);
            fastColorTick = TickCount() + 2;
        }
        SetGDevice(saved);
    }
}

/* Skip entry 209 when collecting the 18 colors. SetEntries uses
   each saved palette index because its start argument is -1. */
void SaveGameColors(void)
{
    short i, index;
    GDHandle saved;

    RGBColor color;

    color.red = color.blue = color.green = 0;

    /* Keep the entries black until we can read the front device. */
    for (i = 0; i < 19; ++i) {
        if (i != 2) {
            if (i < 2)
                index = i;
            else if (i > 2)
                index = i - 1;
            pictureColors[index].value = i + 207;
            pictureColors[index].rgb = color;
        }
    }
    if (qd.thePort != FrontWindow() || raftPaused)
        return;

    saved = GetGDevice();
    SetGDevice(displayDevice);
    for (i = 0; i < 19; ++i) {
        if (i != 2) {
            if (i < 2)
                index = i;
            else if (i > 2)
                index = i - 1;
            Index2Color(i + 207, &color);
            pictureColors[index].value = i + 207;
            pictureColors[index].rgb = color;
        }
    }
    slowColorTick = fastColorTick = TickCount();
    SetGDevice(saved);
}

/* The guide includes 61 topics. Its control reports a direction in
   the high word and an item number in the low word of a click. */
unsigned long TrailDialog(ItemHandle item, ItemEvent *event)
{
    Rect area;
    ItemHandle field;
    short changed;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            field = FindItem(item, 2);
            ShowControl((ControlHandle)(**field).data);
            field = FindItem(item, 6);
            ShowControl((ControlHandle)(**field).data);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6010, 16010, 0, displayDepth, false);
            SetDPItem(item, 3, PatternItem, (unsigned long)&qd.black);
            SetDPItem(item, 4, DrawPageTitle, 0);
            SetDPItem(item, 5, DrawPageText, 0);
            SetDPItem(item, 7, DrawPageNumber, 0);
            /* A negative page number requests that page directly. Otherwise
               choose a starting page from the current journey. */
            if (pageNumber >= 0)
                ChoosePage();
            else
                pageNumber = -pageNumber;
        }
        return DIALOG_RESOURCE(centerStyle, 6020);
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            changed = 0;
            switch (event->detail.where.v) {
            case 1:
                if (pageNumber < lastGuidePage) {
                    pageNumber++;
                    changed = 1;
                }
                break;
            case 2:
                if (pageNumber > 1) {
                    pageNumber--;
                    changed = 1;
                }
                break;
            }
            /* Only the title, text and page number change on a page turn. */
            if (changed) {
                field = FindItem(item, 4);
                area = (**field).bounds;
                InvalRect(&area);
                field = FindItem(item, 5);
                area = (**field).bounds;
                InvalRect(&area);
                field = FindItem(item, 7);
                area = (**field).bounds;
                InvalRect(&area);
            }
            break;
        case 6:
            QueueAction(PageIndex);
            break;
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* A negative list result is a single click. A double click accepts
   the new selection and returns to the guide. */
unsigned long PageIndex(ItemHandle item, ItemEvent *event)
{
    Cell cell;
    ItemHandle field;
    ListHandle list;
    short i;
    Str255 text;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 3, WagonList, 128);
            field = FindItem(item, 3);
            list = (ListHandle)(**field).data;
            LAddRow(lastGuidePage, 0, list);
            cell.v = cell.h = 0;
            for (i = 1; i <= lastGuidePage; i++) {
                GetIndString(text, 3150, i);
                LSetCell(text + 1, text[0], cell, list);
                cell.v++;
            }
            selectedPage = pageNumber;
            cell.v = pageNumber - 1;
            LSetSelect(true, cell, list);
            LAutoScroll(list);
            SetItemSize(item, 3, 12);
            SetItemFace(item, 3, normal);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, normal);
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6170);
    case keyItem:
        return 0;
    case clickItem:
        switch (event->detail.where.h) {
        case 3:
            if (event->detail.where.v < 0) {
                selectedPage = -event->detail.where.v;
                break;
            }
            selectedPage = event->detail.where.v;
            /* Fall through. */
        case 1:
            pageNumber = selectedPage;
            /* Fall through. */
        case 2:
            pageNumber = -pageNumber;
            ClearDialogKeys();
            QueueAction(TrailDialog);
            break;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* Pad a single digit before adding the page total. Restore the
   drawing port's font and origin for the other Guide Book items. */
unsigned long DrawPageNumber(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    Str255 text, number;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        TextMode(srcCopy);
        TextFont(6322);
        TextFace(normal);
        TextSize(12);
        MoveTo(0, 12);
        if (pageNumber < 10)
            CopyString(pageNumberSpace, text);
        else
            text[0] = 0;
        NumToString(pageNumber, number);
        AppendString(number, text);
        AppendString(pageTotalSuffix, text);
        DrawString(text);
        SetOrigin(0, 0);
        TextMode(mode);
        TextFont(font);
        TextFace(face);
        TextSize(size);
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Three consecutive topics share a word-length string resource. */
unsigned long DrawPageText(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    long group, index;
    Rect bounds;
    Handle text;
    short length;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        group = (pageNumber - 1) / 3U;
        index = (pageNumber - 1) % 3U + 1;
        GetWordString(3151 + group, index, &text, &length);
        if (text) {
            HLock(text);
            TextMode(srcCopy);
            TextFont(6322);
            TextFace(normal);
            TextSize(12);
            bounds.top = 0;
            bounds.left = 0;
            bounds.bottom = 160;
            bounds.right = 230;
            TextBox(*text, length, &bounds, 0);
            DisposHandle(text);
            SetOrigin(0, 0);
            TextMode(mode);
            TextFont(font);
            TextFace(face);
            TextSize(size);
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* The page number also indexes the title list. Start the baseline
   one font ascent below the top of the title box. */
unsigned long DrawPageTitle(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    Str255 title;
    FontInfo info;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        TextMode(srcCopy);
        TextFont(6322);
        TextFace(bold);
        TextSize(14);
        GetIndString(title, 3150, pageNumber);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        GetFontInfo(&info);
        MoveTo(0, info.ascent);
        DrawString(title);
        SetOrigin(0, 0);
        TextMode(mode);
        TextFont(font);
        TextFace(face);
        TextSize(size);
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* While a leg is in progress, show the departure landmark. On
   arrival the same route flags select the destination topic. */
void ChoosePage(void)
{
    short landmark, firstFork, secondFork;

    landmark = displayGame->landmark;
    /* The two route bits choose which landmark page to use where
       the trail branches. Page numbers follow the guide's own order. */
    firstFork = displayGame->routeChoice & 1;
    secondFork = displayGame->routeChoice & 2;
    if (displayGame->legLength - displayGame->milesLeft != displayGame->legLength) {
        switch (landmark) {
        case -1:
            pageNumber = 33;
            break;
        case 0:
            pageNumber = 33;
            break;
        case 1:
            pageNumber = 37;
            break;
        case 2:
            pageNumber = 7;
            break;
        case 3:
            pageNumber = 26;
            break;
        case 4:
            pageNumber = 13;
            break;
        case 5:
            pageNumber = 27;
            break;
        case 6:
            pageNumber = 34;
            break;
        case 7:
            pageNumber = 54;
            break;
        case 8:
            if (firstFork)
                pageNumber = 54;
            else
                pageNumber = 24;
            break;
        case 9:
            pageNumber = 32;
            break;
        case 10:
            pageNumber = 53;
            break;
        case 11:
            pageNumber = 25;
            break;
        case 12:
            pageNumber = 52;
            break;
        case 13:
            pageNumber = 23;
            break;
        case 14:
            pageNumber = 30;
            break;
        case 15:
            if (secondFork)
                pageNumber = 30;
            else
                pageNumber = 28;
            break;
        case 16:
            pageNumber = 17;
            break;
        default:
            pageNumber = 1;
        }
    } else {
        /* On arrival use the destination page. The next leg starts at
           this same page, so each fork appears one case earlier here. */
        switch (landmark) {
        case -1:
            pageNumber = 33;
            break;
        case 0:
            pageNumber = 37;
            break;
        case 1:
            pageNumber = 7;
            break;
        case 2:
            pageNumber = 26;
            break;
        case 3:
            pageNumber = 13;
            break;
        case 4:
            pageNumber = 27;
            break;
        case 5:
            pageNumber = 34;
            break;
        case 6:
            pageNumber = 54;
            break;
        case 7:
            if (firstFork)
                pageNumber = 54;
            else
                pageNumber = 24;
            break;
        case 8:
            pageNumber = 32;
            break;
        case 9:
            pageNumber = 53;
            break;
        case 10:
            pageNumber = 25;
            break;
        case 11:
            pageNumber = 52;
            break;
        case 12:
            pageNumber = 23;
            break;
        case 13:
            pageNumber = 30;
            break;
        case 14:
            if (secondFork)
                pageNumber = 30;
            else
                pageNumber = 28;
            break;
        case 15:
            pageNumber = 17;
            break;
        case 16:
            pageNumber = 61;
            break;
        default:
            pageNumber = 1;
        }
    }
}

/* WST# begins with a count followed by word-aligned records.
   Copy the selected entry without its two-byte length prefix. */
void GetWordString(short id, short index, Handle *text, short *length)
{
    short count;
    Handle strings;
    Ptr p;

    *text = 0;
    *length = 0;
    strings = GetResource('WST#', id);
    if (strings) {
        HLock(strings);
        count = **(short **)strings;
        if (!count || index > count || index < 1) {
            HUnlock(strings);
            return;
        }
        p = *strings + 2;
        while (--index) {
            if ((long)p & 1)
                ++p;
            p += *(short *)p + 2;
        }
        if ((long)p & 1)
            ++p;
        *length = *(short *)p;
        p += 2;
        if (PtrToHand(p, text, *length) != 0)
            *text = 0;
        HUnlock(strings);
    }
}

unsigned long NoticeAction(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 2050, 1);
            ParamText(text, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(captionStyle, 5400);
    default:
        return 1;
        /* As in RaftDialog, this break preserves the unreachable return. */
        break;
    }
    return 1;
}

/* Allow a second for the picture to appear, then wait nine seconds
   or until the player dismisses the notice. */
unsigned long DeathAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        deathNotice = 0;
        if ((**item).data) {
            QueueEffect(9001);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9150, 19150, 0, displayDepth, false);
            StartTimer(item, 60);
            deathDelay = 0;
        }
        return DIALOG_RESOURCE(sceneStyle, 5300);
    case tickItem:
        if (!deathDelay) {
            deathDelay = 1;
            StopTimer(item);
            StartTimer(item, 540);
        } else {
            CloseAction(DeathAction);
            OpenTrail();
        }
        break;
    case clickItem:
        CloseAction(DeathAction);
        OpenTrail();
        break;
    case closeItem:
        deathNotice = 0;
        StopTimer(item);
        break;
    default:
        return 1;
    }
    return 1;
}

/* Leave the lobby immediately. An active journey needs a save
   prompt before it can return to the title screen. */
void ExitGame(void)
{
    ClearTransfer();
    if (sessionState == 0)
        EndSession();
    else if (sessionState == 1) {
        LeaveLobby();
        CloseAction(OccupationHelp);
        CloseAction(StoreHelp);
        EndSession();
    } else if (sessionState == 2)
        ConfirmExit(2, 0);
}

/* Export the journal as a SimpleText document. During travel the
   text is rebuilt from messages only for the duration of the write. */
void ExportTrailLog(void)
{
    Str63 name;
    SFReply reply;
    Point where;
    Rect *bounds;
    Handle handle;
    short error;

    handle = GetResource('DLOG', -3999);
    if (!handle)
        ReportError(ResError(), exportResourceError);
    HLock(handle);
    bounds = (Rect *)*handle;
    CenterDialogBounds(bounds);
    HUnlock(handle);
    where.v = bounds->top;
    where.h = bounds->left;
    SFPutFile(where, exportPrompt, logName, 0, &reply);
    if (reply.good) {
        CopyString(reply.fName, name);
        exportVolume = reply.vRefNum;
        FSDelete(name, exportVolume);
        error = Create(name, exportVolume, 'ttxt', 'TEXT');
        if (sessionState == 2 && !error) {
            InitJournal();
            ExportMessages(modelText);
        }
        if (!error)
            error = OpenExport(name, &exportFile);
        else
            return;
        if (!error) {
            handle = (Handle)TEGetText(modelText);
            HLock(handle);
            error = WriteExport(exportFile, *handle, (unsigned short)(**modelText).teLength);
            HUnlock(handle);
        }
        if (sessionState == 2 && !error)
            InitJournal();
        if (exportFile != -1)
            CloseFile(&exportFile);
        UnloadSeg(ExportMessages);
        if (error != 0)
            FSDelete(name, exportVolume);
    }
}

/* A canceled restore can leave only some of its buffers allocated.
   Clear each pointer as it is released so another exit is safe. */
void ClearTransfer(void)
{
    if (restoreNames) {
        DisposPtr(restoreNames);
        restoreNames = 0;
    }
    if (restoreGame) {
        DisposPtr(restoreGame);
        restoreGame = 0;
    }
    if (restore) {
        DisposPtr((Ptr)restore);
        restore = 0;
    }
    if (restoreData) {
        DisposPtr(restoreData);
        restoreData = 0;
    }
    UnloadSeg(ChooseRestoredWagon);
}

/* Reset the network state from the old session. An ORDC file goes
   straight back to the trail. A train first needs a wagon selection. */
void RestoreJourney(void)
{
    Record *party;
    MenuHandle menu;
    short i;

    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    DisableItem(menu, 1);
    PrepareRestore();
    /* LoadJourney returns zero or one. This call tests its low byte. */
    if (!(Boolean)LoadJourney())
        EndSession();
    else {
        game->flags = 0;
        game->host = sender;
        game->pauseSlot = 255;
        if (game->option581 == 2)
            game->option581 = 1;
        for (i = 0; i < maxPlayers; ++i)
            restore->status[i] = 255;
        for (i = 0; i < game->slotCount; ++i) {
            if (game->slots[i] != 255) {
                localSlot = i;
                restore->status[i] = 0;
                party = &game->records[game->slots[i]];
                party->wagonFlags = 0;
                party->extraFlags = 0;
                party->requestedItem = 255;
            }
        }
        if (documentType == 'ORDC') {
            resumedJournal = 1;
            resumeSingle = 1;
            activityDepth = 0;
            game->records[game->slots[localSlot]].recipient = sender;
            game->count = 1;
            game->recordCount = 1;
            game->flags = trainActive;
            CopyModel(game, displayGame);
            CopyModel(game, savedGame);
            lastModelTime = 0;
            ResumeJourney();
        } else {
            restore->sender = sender;
            restore->count = game->count;
            restore->phase = 0;
            CopyString(game->gameName, restore->gameName);
            BlockMove((Ptr)game->leaderNames, (Ptr)restore->leaders, sizeof(game->leaderNames));
            QueueAction(ChooseRestoredWagon);
        }
    }
}

/* Return true for an immediate quit. In session state 2 the save
   dialog must finish before the application can close. */
Boolean RequestQuit(void)
{
    Boolean quit;

    ClearTransfer();
    if (sessionState == 1) {
        LeaveLobby();
        QuitApplication();
        quit = true;
    } else if (sessionState == 2) {
        ConfirmQuit(2, 0);
        quit = false;
    } else {
        QuitApplication();
        quit = true;
    }
    return quit;
}

void CancelRestore(void)
{
    ClearTransfer();
    EndSession();
}

/* State 2 is an active game. Put the trail behind the save prompt. */
void ConfirmExit(long state, long message)
{
#pragma unused(message)
    switch (state) {
    case 2:
        QueueAction(ShowTrail);
        QueueAction(SaveBeforeExit);
        break;
    }
}

/* Button 3 skips saving. A solo player can end the session here.
   Event 7 tells the other wagons that this journey is ending. */
unsigned long SaveBeforeExit(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3000, 2);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
        }
        return DIALOG_RESOURCE(mapStyle, 5230);
    case clickItem:
        if (event->detail.where.h == 3) {
            if (displayGame->count == 1)
                EndSession();
            else
                SendPartyEvent(broadcast, 7, 0, 0);
        } else if (!(displayGame->flags & trainMoving)) {
            if (SaveJourney()) {
                if (displayGame->count == 1)
                    EndSession();
                else
                    SendPartyEvent(broadcast, 7, 0, 0);
            } else
                OpenTrail();
        } else
            QueueAction(SaveAfterTravel);
        break;
    }
    return 1;
}

/* Button 3 skips saving. A solo player can quit here. In a wagon
   train, event 8 tells the other players about the quit request. */
unsigned long SaveBeforeQuit(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
            GetIndString(text, 3000, 3);
            ParamText(text, 0, 0, 0);
        }
        return DIALOG_RESOURCE(mapStyle, 5230);
    case clickItem:
        if (event->detail.where.h == 3) {
            if (displayGame->count == 1)
                QuitApplication();
            else
                SendPartyEvent(broadcast, 8, 0, 0);
        } else if (!(displayGame->flags & trainMoving)) {
            if (SaveJourney()) {
                if (displayGame->count == 1)
                    QuitApplication();
                else
                    SendPartyEvent(broadcast, 8, 0, 0);
            } else
                OpenTrail();
        } else
            QueueAction(SaveAfterTravel);
        break;
    }
    return 1;
}

/* Use the same trail backdrop as Exit, but ask to quit the app. */
void ConfirmQuit(long state, long message)
{
#pragma unused(message)
    switch (state) {
    case 2:
        QueueAction(ShowTrail);
        QueueAction(SaveBeforeQuit);
        break;
    }
}

/* Saving is unavailable during travel. Dismissing this notice
   returns to the trail without writing a file. */
unsigned long SaveAfterTravel(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3024, 2);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        CloseAction(SaveAfterTravel);
        OpenTrail();
        return 1;
    }
    return 0;
}

/* Restore the File menu for play, reopen the trail and release
   the temporary buffers used while choosing a saved wagon. */
void ResumeJourney(void)
{
    MenuHandle menu;

    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    EnableItem(menu, 4);
    EnableItem(menu, 2);
    DisableItem(menu, 1);
    OpenTrail();
    sessionState = 2;
    ClearTransfer();
}

void PrepareRestore(void)
{
    if (!restore)
        restore = (RestoredSession *)NewPtr(sizeof(RestoredSession));
}

/* Keep the previous wagon selected as the available rows change.
   A single available wagon is selected automatically. */
short FillRestoreList(ListHandle list, unsigned char *slots, short *selection)
{
    Cell cell;
    short count, previous, row, i;

    row = -1;
    if (*selection != -1)
        previous = slots[*selection];
    else
        previous = -1;
    cell.v = cell.h = 0;
    for (i = 0; i < maxPlayers; ++i) {
        if (restore->status[i] == 0) {
            slots[cell.v] = i;
            LAddRow(1, cell.v, list);
            LSetCell(restore->leaders[i] + 1, restore->leaders[i][0], cell, list);
            if (previous == i)
                row = cell.v;
            ++cell.v;
        }
    }
    count = cell.v;
    if (count) {
        if (cell.v == 1)
            row = 0;
        if (row != -1) {
            cell.v = row;
            LSetSelect(true, cell, list);
            *selection = row;
        } else
            *selection = -1;
    } else
        *selection = -1;
    return count;
}

/* The selected wagon becomes record zero when continuing alone.
   Keep the original slot so its leader name still matches. */
unsigned long ChooseRestoredWagon(ItemHandle item, ItemEvent *event)
{
    short i;
    ItemHandle field;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
            SetDPItem(item, 3, WagonList, 128);
            field = FindItem(item, 3);
            restoreList = (ListHandle)(**field).data;
            restoreRow = -1;
            restorePhase = restore->phase;
            restoreCount = FillRestoreList(restoreList, restoreSlots, &restoreRow);
            transferStatus = -3;
            StartTimer(item, 15);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9180);
    case tickItem:
        switch (transferStatus) {
        case 1:
            localSlot = restoreSlots[restoreRow];
            ResumeJourney();
            break;
        case 2:
            transferStatus = -3;
            break;
        case -1:
        case 3:
            transferStatus = -3;
            break;
        default:
            transferStatus = -3;
            break;
        case -3:
        case -2:
            break;
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 3:
            /* A single click only selects a row. A double click also
               continues as though the player had pressed the accept button. */
            if (event->detail.where.v < 0) {
                restoreRow = -event->detail.where.v - 1;
                break;
            }
            restoreRow = event->detail.where.v - 1;
            /* Fall through. */
        case 1:
            if (restoreRow == -1 || restoreRow >= restoreCount)
                CancelRestore();
            else {
                resumedJournal = 1;
                activityDepth = 0;
                localSlot = restoreSlots[restoreRow];
                /* Keep the saved slot number, but move its wagon to record
                   zero and mark every other slot vacant. */
                for (i = 0; i < game->slotCount; ++i) {
                    if (i != localSlot)
                        game->slots[i] = 255;
                }
                if (game->slots[localSlot] != 0) {
                    game->records[0] = game->records[game->slots[localSlot]];
                    game->slots[localSlot] = 0;
                }
                game->records[0].recipient = sender;
                game->count = 1;
                game->recordCount = 1;
                game->flags = trainActive;
                CopyModel(game, displayGame);
                CopyModel(game, savedGame);
                lastModelTime = 0;
                ResumeJourney();
            }
            break;
        case 2:
            CancelRestore();
            break;
        }
        break;
    case closeItem:
        ClearDialogKeys();
        StopTimer(item);
        break;
    }
    return 1;
}

/* Slide lower entries down, leaving equal scores in their old order. */
short InsertScore(long score, Str255 text)
{
    short rank, i;

    if ((rank = QualifyingRank(score)) == -1)
        return -1;
    if (rank < maxScores - 1)
        for (i = maxScores - 1; i > rank; i--)
            legends.entries[i] = legends.entries[i - 1];
    legends.entries[rank].points = score;
    CopyString(text, legends.entries[rank].name);
    if (legends.count < legends.capacity)
        legends.count++;
    return rank;
}

void SaveScores(void)
{
    WriteScores(scoreCategory, &legends);
    UnlockScores();
}

void ReadScores(short train)
{
    scoreCategory = train;
    LoadScores(train, &legends);
}

short FindScore(const unsigned char *name, long score)
{
    short i;

    for (i = 0; i < legends.count; i++)
        if (!CompareNames(name, legends.entries[i].name) && legends.entries[i].points == score)
            return i;
    return -1;
}

/* Empty rows display a blank name and a zero score. */
void GetScore(short index, long *score, Str255 name)
{
    if (index < legends.count) {
        *score = legends.entries[index].points;
        CopyString(legends.entries[index].name, name);
    } else {
        *score = 0;
        name[0] = 0;
    }
}

short ScoreCount(void)
{
    return legends.count;
}

void OpenScoreFile(short train)
{
    LockScores();
    RefreshScores(train, &legends);
}

/* Preserve the original shift bound. Removing a middle entry also
   copies the unused successor into the old final slot. At capacity
   that final read extends past the table in the MPW build. */
void DeleteScore(short rank)
{
    short i;

    if (rank >= 0 && rank <= legends.count - 1) {
        if (rank < legends.count - 1)
            for (i = rank; i < legends.count; i++)
                legends.entries[i] = legends.entries[i + 1];
        legends.count--;
    }
}

void RemoveScore(const unsigned char *name, long score)
{
    short rank;

    if ((rank = FindScore(name, score)) != -1)
        DeleteScore(rank);
}

/* A score of zero never qualifies. A non-full list can accept a
   positive score even when it falls below every previous entry. */
short QualifyingRank(long score)
{
    short rank;

    if (score < 1)
        return -1;
    for (rank = 0; rank < legends.count; rank++)
        if (score > legends.entries[rank].points)
            return rank;
    if (legends.count < maxScores)
        return rank;
    return -1;
}

/* The caller tests for zero to identify an exact match. */
short CompareNames(const unsigned char *left, const unsigned char *right)
{
    short length = left[0];
    short otherLength = right[0];
    short i;

    if (length != otherLength)
        return -1;

    i = length;
    while (i > 0) {
        if (left[i] != right[i])
            return -1;
        i--;
    }
    return i;
}

/* Startup calls this empty procedure to load Main2. */
void LoadMain2Segment(void)
{
}

/* Count only the completed legs in the current path. A previous
   landmark in another path means this path starts at step zero. */
short CompletedMapSteps(short leg, short path)
{
    short last, steps, first, i;

    steps = 0;
    first = -1;
    switch (leg) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        if (path == firstStretch)
            first = 0;
        break;
    case 7:
    case 8:
    case 9:
        if (path == greenRiverCutoff || path == fortBridgerRoute)
            first = 7;
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        if (path == middleStretch)
            first = 10;
        break;
    case 14:
    case 15:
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

void CloseMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        ReleaseResource((Handle)mapPaths[path]);
}

void OpenMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        mapPaths[path] = (MapPath)GetResource('HVof', 128 + path);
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

/* Buttons one through three correspond to the three model values
   starting at zero. Button four explains the choice. */
unsigned long ChoosePace(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    short pace;

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6050);
    case clickItem:
        if (event->detail.where.h == 4)
            QueueAction(PaceHelp);
        else {
            pace = event->detail.where.h - 1;
            if (pace != displayGame->pace)
                ChangePace(2, pace);
            else
                QueueAction(SamePace);
        }
        break;
    }
    return 1;
}

/* Each pace label begins with a capital letter. The notice inserts
   the label in the middle of a sentence. */
unsigned long SamePace(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3009, displayGame->pace + 1);
            text[1] += 'a' - 'A';
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6051);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* Dismiss the help sheet back to the pace choices. */
unsigned long PaceHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(centerStyle, 6060);
    case clickItem:
        ClearDialogKeys();
        QueueAction(ChoosePace);
        break;
    }
    return 1;
}

/* Pace applies to the entire wagon train. Send the dated event
   and the model command with the same zero-based choice. */
void ChangePace(long action, long pace)
{
    switch (action) {
    case 2:
        BroadcastTrailAction(5, pace);
        SendModelCommand(2, pace, 0);
        break;
    }
    OpenTrail();
}

/* Compare the wagon before departure with the local copy after
   the last rock. Survivors see the landing dialog first. */
void FinishRafting(void)
{
    Record *party;
    Handle effect;
    short member, i;

    StopEffect();
    raftDamage.slot = localSlot;
    raftDamage.command = 61;
    party = &displayGame->records[displayGame->slots[localSlot]];
    for (i = 0; i < 5; ++i)
        raftDamage.drowned[i] = false;
    for (i = 0; i < supplyCount; ++i)
        raftDamage.lost[i] = party->supplies[i] - raftParty.supplies[i];
    for (member = 0; member < 5; ++member)
        if (raftDrowned[member])
            raftDamage.drowned[member] = true;
    if (raftParty.living)
        QueueAction(RaftLanding);
    else {
        SendMessage(2, displayGame->host, &raftDamage, sizeof(raftDamage), true);
        CloseAction(RaftDialog);
        effect = GetResource('snd ', 9006);
        if (effect)
            HUnlock(effect);
        UnloadSeg(BeginRafting);
    }
}

/* Each wagon chooses its own rations. A repeated choice only
   opens the notice and leaves the model alone. */
unsigned long ChooseRations(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    enum { rationButtonOffset = -1 };
    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6030);
    case clickItem:
        if (event->detail.where.h == 4)
            QueueAction(RationsHelp);
        else if (event->detail.where.h + rationButtonOffset == displayGame->records[displayGame->slots[localSlot]].rations)
            QueueAction(SameRations);
        else {
            ChangeRations(event->detail.where.h + rationButtonOffset);
            OpenTrail();
        }
        break;
    }
    return 1;
}

/* Lowercase every capital so that the two-word label also fits
   naturally into the dialog sentence. */
unsigned long SameRations(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short i;
    signed char letter;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3010, displayGame->records[displayGame->slots[localSlot]].rations + 1);
            for (i = text[0]; i > 0; --i) {
                if ((letter = text[i]) >= 'A' && letter <= 'Z')
                    text[i] += 'a' - 'A';
            }
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6031);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* Dismiss the help sheet back to the ration choices. */
unsigned long RationsHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(centerStyle, 6040);
    case clickItem:
        ClearDialogKeys();
        QueueAction(ChooseRations);
        break;
    }
    return 1;
}

/* The low five bits identify the wagon. The upper bits carry
   its new ration level in the dated event. */
void ChangeRations(unsigned char rations)
{
    DatedEvent message;

    SendModelCommand(0, rations, 0);
    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = 43;
    message.detail = localSlot + (rations << 5);
    SendMessage(0, broadcast, &message, sizeof(message), true);
}

/* A tipped or swamped wagon gets an itemized loss report. For a
   normal crossing the dialog just shows the outcome string. The
   two timer intervals together span 180 ticks. */
unsigned long EndCrossing(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short index;

    switch (event->kind) {
    case openItem:
        crossingDamage = crossingResult == tipped || crossingResult == swamped;
        if (!(**item).data) {
            crossingReported = false;
            if (crossingDamage) {
                RiverLosses();
                reportInterval = GameRandom(180);
                reportRemaining = 0;
                (**item).attributes = lossStyle;
            } else {
                reportInterval = 3;
                reportRemaining = 0;
                if (crossingResult == stuckInMud)
                    index = 2;
                else if (crossingResult == wetSupplies)
                    index = 3;
                else
                    index = 1;
                GetIndString(text, 3021, index);
                ParamText(text, 0, 0, 0);
            }
            RefreshLandmark();
        } else {
            if (crossingDamage)
                SetDPItem(item, 3, DrawCrossingLosses, 0);
            StartTimer(item, reportInterval);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        if (crossingDamage)
            return DIALOG_RESOURCE(centerStyle, 6330);
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        reportRemaining = 0;
        reportInterval = 180;
        /* A click skips the rest of the delay. */
    case tickItem:
        if (reportRemaining)
            OpenTrail();
        else {
            reportRemaining = 180 - reportInterval;
            StopTimer(item);
            StartTimer(item, reportRemaining);
            if (!reportRemaining)
                ++reportRemaining;
        }
        break;
    case closeItem:
        crossingActive = 0;
        StopTimer(item);
        if (!crossingReported)
            SendCrossingLosses();
        if (deathNotice) {
            game->flags &= ~trainMoving;
            QueueAction(DeathAction);
            QueueAction(NoticeAction);
        }
        UnloadSeg(RiverDialog);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Erase the margins on both sides of a centered heading so that
   a shorter replacement leaves no letters from the previous one. */
void DrawStatusHeading(const unsigned char *text, short baseline, short width)
{
    Rect area;

    area.left = 0;
    area.right = (width - StringWidth(text)) / 2;
    area.bottom = baseline + 2;
    area.top = area.bottom - 12;
    EraseRect(&area);
    MoveTo(area.right, baseline);
    DrawString(text);
    area.left = qd.thePort->pnLoc.h;
    area.right = width;
    EraseRect(&area);
}

/* Clear the old text up to the start of the new right-aligned string. */
void DrawAmount(const unsigned char *text, short left, short baseline)
{
    Rect area;

    area.left = left;
    area.bottom = baseline + 2;
    area.top = baseline - 10;
    area.right = 116 - StringWidth(text);
    EraseRect(&area);
    MoveTo(area.right, baseline);
    DrawString(text);
}

void DrawStatusLabel(short index, short baseline)
{
    Str255 text;

    GetIndString(text, 3013, index);
    MoveTo(3, baseline);
    DrawString(text);
}

/* Install the changing weather picture and thermometer once the
   status panel exists. The second picture always uses frame 10. */
unsigned long ShowStatus(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data) {
            SetDPItem(item, 1, MonitorStatus, 0);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 5600, 15600, displayGame->weather, displayDepth, false);
            SetDPItem(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, 5600, 15600, 10, displayDepth, false);
            SetDPItem(item, 4, DrawThermometer, 0);
            UnloadSeg(EnterLobby);
            UnloadSeg(TitleDialog);
            UnloadSeg(BuySupplies);
        } else {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
        }
        return DIALOG_RESOURCE(statusStyle, 5600);
    }
    return 0;
}

/* The initial paint includes fixed labels. Later updates replace
   the values and blink the low food and poor health warnings. */
void DrawStatus(ItemHandle item, Boolean full)
{
    unsigned char pace, slot;
    short i, state;
    unsigned char crossingWagons;
    Record *party;
    short font, face, mode, size;
    Str255 text, suffix;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    slot = savedGame->slots[localSlot];
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    if (full) {
        TextFace(bold);
        TextSize(14);
        GetIndString(text, 3013, 1);
        DrawStatusHeading(text, 18, 119);
    }
    TextSize(12);
    if (full) {
        GetIndString(text, 3013, 10);
        MoveTo(37, 129);
        DrawString(text);
        GetIndString(text, 3013, 11);
        MoveTo(41, 177);
        DrawString(text);
    }
    TextFace(normal);
    GetIndString(text, 3014, savedGame->month);
    text[++text[0]] = ' ';
    NumToString(savedGame->day, suffix);
    AppendString(suffix, text);
    text[++text[0]] = ',';
    text[++text[0]] = ' ';
    NumToString(savedGame->year, suffix);
    AppendString(suffix, text);
    DrawStatusHeading(text, 34, 119);

    /* The list supplies two lines for each weather code. */
    GetIndString(text, 3012, savedGame->weather * 2 + 1);
    DrawStatusHeading(text, 90, 53);
    GetIndString(text, 3012, savedGame->weather * 2 + 2);
    DrawStatusHeading(text, 102, 53);

    if (full) {
        DrawStatusLabel(6, 141);
        DrawStatusLabel(7, 153);
        DrawStatusLabel(3, 189);
        DrawStatusLabel(4, 201);
        DrawStatusLabel(5, 213);
        DrawStatusLabel(2, 225);
        DrawStatusLabel(13, 248);
    }
    NumToString(savedGame->milesLeft, text);
    GetIndString(suffix, 3013, 9);
    AppendString(suffix, text);
    DrawAmount(text, 75, 141);
    FormatAmount((unsigned short)savedGame->totalMiles, text);
    AppendString(suffix, text);
    MoveTo(116 - StringWidth(text), 153);
    DrawString(text);
    pace = savedGame->pace + 1;
    GetIndString(text, 3009, pace);
    DrawAmount(text, 60, 189);
    GetIndString(text, 3010, savedGame->records[slot].rations + 1);
    DrawAmount(text, 60, 201);

    /* Emphasize low food and the worst health band on alternate draws. */
    FormatAmount(savedGame->records[slot].supplies[food], text);
    GetIndString(suffix, 3013, 8);
    AppendString(suffix, text);
    if (savedGame->records[slot].supplies[food] <= 100 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 213);
    TextFace(normal);
    GetIndString(text, 3007, savedGame->records[slot].groupHealth / 35 + 1);
    if (savedGame->records[slot].groupHealth / 35 + 1 >= 4 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 225);
    TextFace(normal);
    /* A crossing takes priority over the train's travel flags. */
    crossingWagons = 0;
    for (i = 0; i < savedGame->slotCount; ++i) {
        if (savedGame->slots[i] != 255) {
            party = &savedGame->records[savedGame->slots[i]];
            if (party->extraFlags & 2)
                ++crossingWagons;
        }
    }
    if (crossingWagons)
        state = 11;
    else if (savedGame->flags & trainResting)
        state = 4;
    else if (!(savedGame->flags & trainMoving))
        state = 10;
    else if (savedGame->flags & trainDelayed)
        state = 5;
    else if (savedGame->flags & trainMoving)
        state = 9;
    GetIndString(text, 3009, state);
    if ((state == 8 || state == 4 || state == 5 || state == 13) && statusBlink < 1)
        TextFace(bold);
    DrawAmount(text, 40, 248);
    TextFace(normal);

    /* Alternate the emphasis on successive paints. The travel state
       and the three warnings above use opposite phases. */
    if (statusBlink < 1)
        ++statusBlink;
    else
        statusBlink = 0;
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* The serial is a byte although the update counter is a long.
   Once the counter exceeds 255 the equality test always fails. */
unsigned long MonitorStatus(ItemHandle item, ItemEvent *event)
{
    unsigned long handled = 1;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            if (displayGame->slots[localSlot] != 255)
                CopyModel(displayGame, savedGame);
            SetItemPicture((**item).parent, 2, 5600, 15600, savedGame->weather, displayDepth, true);
        }
        break;
    case tickItem:
        if (statusSerial != modelUpdates) {
            statusSerial = modelUpdates;
            if (displayGame->weather != savedGame->weather) {
                SetItemPicture((**item).parent, 2, 5600, 15600, displayGame->weather, displayDepth, true);
            }
            if (displayGame->slots[localSlot] != 255 && displayGame->flags != 0)
                CopyModel(displayGame, savedGame);
            else
                break;
            if (!(**item).suspendCount)
                DrawStatus(item, false);
        }
        break;
    case drawItem:
        DrawStatus(item, true);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

unsigned long DrawThermometer(ItemHandle item, ItemEvent *event)
{
    short step;
    RGBColor background, foreground;
    Rect area;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            displayedTemperature = 0;
            StartTimer(item, 15);
        }
        break;
    case tickItem:
        if (displayedTemperature == savedGame->temperature)
            break;
        displayedTemperature = savedGame->temperature;
        if ((**item).suspendCount)
            break;
        /* Fall through to draw the new level. */
    case drawItem:
        area = (**item).bounds;
        step = (area.bottom - area.top) / 5;
        area.top = area.bottom - displayedTemperature * step;
        if (colorDisplay) {
            GetForeColor(&foreground);
            GetBackColor(&background);
            RGBForeColor(&thermometerColor);
            BackColor(whiteColor);
        }
        PaintRect(&area);
        area.bottom = area.top;
        area.top = (**item).bounds.top;
        EraseRect(&area);
        if (colorDisplay) {
            RGBBackColor(&background);
            RGBForeColor(&foreground);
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

/* Align the occupation label to the left of center and the name of
   the profession to the right. Restore the caller's text settings. */
void DrawOccupation(ItemHandle item)
{
    short font, face, mode, size;
    short y, width;
    unsigned short center;
    Str255 text;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    center = ((**item).bounds.right - (**item).bounds.left) / 2;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    GetIndString(text, 3005, 9);
    width = StringWidth(text);
    y = 16;
    MoveTo(center - width, y);
    DrawString(text);
    MoveTo(center + 4, y);
    GetIndString(text, 3005, statusOccupation);
    DrawString(text);
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* Map the wagon slot to a record, then convert its occupation to
   a one-based string list index. An update can reuse this index. */
unsigned long ShowOccupation(ItemHandle item, ItemEvent *event)
{
    unsigned char index;
    Record *party;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusOccupation = party->occupation + 1;
        }
        break;
    case drawItem:
        DrawOccupation(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* A member without a specific illness shows the general health
   rating of the wagon. The name and diagnosis may take two rows. */
void DrawPartyHealth(ItemHandle item)
{
    short font, face, mode, size;
    short i, width;
    unsigned short center;
    Rect area;
    Str255 text;
    short y;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    center = ((**item).bounds.right - (**item).bounds.left) / 2;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    area.left = 0;
    y = 16;
    for (i = 0; i < statusMembers; ++i) {
        CopyString(statusNames[i], text);
        width = StringWidth(text);
        /* A name too wide for the left column gets its own line. */
        if (width > center - 10) {
            MoveTo(0, y);
            DrawString(text);
            y += 14;
            text[0] = 0;
        }
        AppendString(nameDash, text);
        area.right = center - StringWidth(text);
        area.bottom = y + 2;
        area.top = area.bottom - 14;
        EraseRect(&area);
        MoveTo(area.right, y);
        DrawString(text);
        if (memberConditions[i] != healthyMember)
            GetIndString(text, 3008, memberConditions[i] + 1);
        else
            GetIndString(text, 3007, statusHealth / 35 + 1);
        /* Erase the tail of the old condition when the new label is shorter. */
        area.left = center + StringWidth(text);
        area.right = (**item).bounds.right - (**item).bounds.left;
        EraseRect(&area);
        MoveTo(center, y);
        DrawString(text);
        y += 14;
    }
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* Keep the names loaded at opening and redraw when a condition
   or the wagon's general health changes. */
unsigned long ShowPartyHealth(ItemHandle item, ItemEvent *event)
{
    short i;
    unsigned char index;
    Record *party;
    long previous;
    Boolean changed;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusHealth = party->groupHealth;
            statusMembers = party->members;
            /* The leader occupies row zero, but only the companions have
               names in the wagon record. Their array starts at zero. */
            CopyString(displayGame->leaderNames[statusSlot], statusNames[0]);
            for (i = 0; i < statusMembers; ++i) {
                memberConditions[i] = party->healthCondition[i];
                if (i > 0)
                    CopyString(party->names[i - 1], statusNames[i]);
            }
        }
        break;
    case tickItem:
        changed = false;
        index = displayGame->slots[statusSlot];
        party = &displayGame->records[index];
        previous = statusHealth;
        statusHealth = party->groupHealth;
        if (statusHealth != previous)
            changed = true;
        for (i = 0; i < statusMembers; ++i) {
            previous = memberConditions[i];
            memberConditions[i] = party->healthCondition[i];
            if (memberConditions[i] != previous)
                changed = true;
        }
        /* Keep the cached conditions current even while a covering
           panel prevents drawing. */
        if (changed && !(**item).suspendCount)
            DrawPartyHealth(item);
        break;
    case drawItem:
        DrawPartyHealth(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* Install the three readouts and invalidate the cached money and
   health when the model resumes with a pending refresh. */
unsigned long WagonStatus(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            statusSlot = localSlot;
            StartTimer(item, 60);
            SetDPItem(item, 3, ShowOccupation, 0);
            SetDPItem(item, 1, ShowSupplies, 0);
            SetDPItem(item, 2, ShowPartyHealth, 0);
        } else
            (**item).attributes = lossStyle;
        return DIALOG_RESOURCE(centerStyle, 6183);
    case tickItem:
        if (refreshWagon && displayGame->flags != 0) {
            refreshWagon = 0;
            statusMoney = -1;
            statusHealth = -1;
        }
        return 1;
    case closeItem:
        StopTimer(item);
        return 1;
    }
    return 0;
}

/* Stock counts occupy the first seven rows. Show oxen in pairs,
   choose singular or plural labels and show money in whole dollars. */
void DrawSupplies(ItemHandle item)
{
    short font, face, mode, size;
    short i, amount, y;
    unsigned short column;
    Rect area;
    Str255 text, money;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    column = ((**item).bounds.right - (**item).bounds.left) * 5 / 14;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    area.left = 0;
    for (i = 0; i < supplyCount; ++i) {
        y = 14 * i + 16;
        if (i == oxen)
            amount = (statusSupplies[i] + 1) / 2;
        else
            amount = statusSupplies[i];
        FormatAmount(amount, text);
        area.right = column - StringWidth(text);
        area.bottom = y + 2;
        area.top = area.bottom - 14;
        EraseRect(&area);
        MoveTo(area.right, y);
        DrawString(text);
        MoveTo(column + 6, y);
        /* String list 3011 has the seven plurals first, followed by
           the seven singular forms in the same supply order. */
        if (amount == 1)
            amount = i + supplyCount + 1;
        else
            amount = i + 1;
        GetIndString(text, 3011, amount);
        AppendString(supplySpaces, text);
        DrawString(text);
    }
    y = 114;
    text[0] = 1;
    text[1] = '$';
    FormatMoney(statusMoney, money);
    /* Shorten the Pascal string by the decimal point and two cents digits. */
    money[0] -= 3;
    AppendString(money, text);
    area.right = column - StringWidth(text);
    area.bottom = y + 2;
    area.top = area.bottom - 14;
    EraseRect(&area);
    MoveTo(area.right, y);
    DrawString(text);
    MoveTo(column + 6, y);
    GetIndString(text, 3016, 1);
    DrawString(text);
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

unsigned long ShowSupplies(ItemHandle item, ItemEvent *event)
{
    short i;
    unsigned char index;
    Record *party;
    long previous;
    Boolean changed;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            for (i = 0; i < supplyCount; ++i)
                statusSupplies[i] = party->supplies[i];
            statusMoney = party->cents;
        }
        break;
    case tickItem:
        changed = false;
        /* Resolve the slot afresh on each tick. A value of 255 means
           the wagon has left, so leave the last counts on display. */
        index = displayGame->slots[statusSlot];
        if (index != 255) {
            party = &displayGame->records[index];
            for (i = 0; i < supplyCount; ++i) {
                previous = statusSupplies[i];
                statusSupplies[i] = party->supplies[i];
                if (statusSupplies[i] != previous)
                    changed = true;
            }
            previous = statusMoney;
            statusMoney = party->cents;
            if (statusMoney != previous)
                changed = true;
            if (changed && displayGame->flags != 0 && !(**item).suspendCount)
                DrawSupplies(item);
        }
        break;
    case drawItem:
        DrawSupplies(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* Each landmark has three pairs of strings. The even entry is
   the traveler's remark. The odd entry is a portrait digit. */
unsigned long TalkToTraveler(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short portrait;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2);
            ParamText(text, 0, 0, 0);
        } else {
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2 - 1);
            portrait = text[1] - '0';
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6080, 16080, portrait, displayDepth, false);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 6080, 16080, 9, displayDepth, false);
        }
        return DIALOG_RESOURCE(centerStyle, 6080);
    }
    return 0;
}

/* With multiple wagons, the model may allow a conversation with
   another player. Otherwise cycle through the local travelers. */
void BeginTalk(void)
{
    if (displayGame->count > 1 && displayGame->allowWagonTalk)
        QueueAction(TalkOptions);
    else {
        if (++speaker > 3)
            speaker = 1;
        CloseAction(TalkToTraveler);
        QueueAction(TalkToTraveler);
    }
}

unsigned long TalkOptions(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    Str255 text;

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6070);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            /* Start a message by choosing the other wagons. */
            GetIndString(text, 3015, 1);
            ParamText(text, "\p", "\p", "\p");
            QueueAction(TalkToWagon);
            break;
        case 2:
            SendModelCommand(12, broadcast, sender);
            break;
        case 3:
            if (++speaker > 3)
                speaker = 1;
            QueueAction(TalkToTraveler);
            break;
        }
        return 1;
    }
    return 0;
}

unsigned long TalkToWagon(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;
    Cell cell;
    short i;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemSize(item, 3, 12);
            SetItemFace(item, 3, normal);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, normal);
            SetDPItem(item, 3, WagonList, 0);
            field = FindItem(item, 3);
            talkList = (ListHandle)(**field).data;
            talkRows = FillWagonList(talkList, 2, talkSlots);
            SetDialogKeys(item, 3, 3, 2, 0, 31, 0, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6090);
    case clickItem:
        switch (event->detail.where.h) {
        case 5:
            for (i = 0, cell.h = 0; i < talkRows; ++i) {
                cell.v = i;
                LSetSelect(true, cell, talkList);
            }
            break;
        case 3:
            if (event->detail.where.v < 0)
                break;
            /* Fall through to accept the selected rows. */
        case 1:
            recipientCount = 0;
            cell.h = cell.v = 0;
            i = 0;
            while (LGetSelect(true, &cell, talkList)) {
                if (displayGame->slots[talkSlots[cell.v]] != 255) {
                    recipients[i] = talkSlots[cell.v];
                    ++recipientCount;
                    ++i;
                }
                ++cell.v;
            }
            ParamText("\p", "\p", "\p", "\p");
            if (recipientCount == 0) {
                QueueAction(TalkOptions);
                return 1;
            }
            if (recipientCount == 1) {
                ParamText("\p to ", displayGame->leaderNames[recipients[0]], "\p", "\p");
            } else if (recipientCount == displayGame->count - 1) {
                recipientCount = 1;
                recipients[0] = broadcast;
            }
            QueueAction(WriteToWagons);
            break;
        case 2:
            ClearDialogKeys();
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}

/* A private message includes the recipient count and slot numbers
   after its Pascal string. A broadcast carries just the string. */
unsigned long WriteToWagons(ItemHandle item, ItemEvent *event)
{
    struct {
        DatedEvent header;
        Str255 text;
    } message;
    short length, i;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 2, 2, 1, 0, 31, 0, 1);
        return DIALOG_RESOURCE(centerStyle, 6100);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            SetDialogKeys(item, 2, 2, 1, 0, 31, 0, 1);
            ItemText(item, 4, message.text);
            if (message.text[0] != 0) {
                message.header.year = displayGame->year;
                message.header.month = displayGame->month;
                message.header.day = displayGame->day;
                message.header.detail = localSlot;
                /* Both forms go to the entire train. The recipient list follows
                   the text without changing the Pascal string's length byte. */
                if (recipients[0] != broadcast) {
                    message.header.event = 118;
                    length = message.text[0];
                    message.text[++length] = recipientCount;
                    for (i = 0; i < recipientCount; ++i)
                        message.text[++length] = recipients[i];
                    length = length + 7;
                } else {
                    message.header.event = 119;
                    length = message.text[0] + 7;
                }
                /* Count six header bytes and the length byte. */
                SendMessage(0, broadcast, &message, length, false);
                SetItemText(item, 4, "\p");
                SelectItemText(item, 4, 0, 32000);
            }
            break;
        case 2:
            OpenTrail();
            break;
        }
        return 1;
    case closeItem:
        ClearDialogKeys();
        break;
    default:
        return 0;
    }
    return 1;
}

/* Quote in units the player sees, using paired oxen and whole
   dollars. Keep the final team of oxen out of any counteroffer. */
void SetupTrade(void)
{
    short available[noItem], held[noItem], prices[noItem];
    short done;
    long wantedCost, paymentCost;
    float value, rate;
    short low, high;
    short maximum;
    long quantity;
    short payment, i;

    done = 0;
    if (displayGame->count == 1) {
        low = 80;
        high = 120;
    } else {
        low = 100;
        high = 150;
    }

    /* Compare prices in cents per trading unit. A cash unit is one
       dollar and the store's box price covers twenty rounds. */
    for (i = 0; i <= cash; ++i) {
        if (i == cash) {
            held[cash] = displayGame->records[displayGame->slots[localSlot]].cents / 100;
            prices[cash] = 100;
        } else {
            if (i == oxen)
                held[oxen] = displayGame->records[displayGame->slots[localSlot]].supplies[oxen] / 2;
            else
                held[i] = displayGame->records[displayGame->slots[localSlot]].supplies[i];
            if (i == ammunition)
                prices[i] = basePrices[i] / 20;
            else
                prices[i] = basePrices[i];
        }
        available[i] = 1;
    }
    available[wantedItem] = 0;

    /* Draw a different item in payment.
       The flags track which alternatives have already failed. */
    while (!done) {
        do {
            payment = GameRandom(noItem);
        } while (payment == wantedItem);
        wantedCost = prices[wantedItem];
        paymentCost = prices[payment];
        /* Convert the request into units of the proposed payment, then
           apply a random percentage and drop any fractional unit. */
        value = (float)wantedCost / (float)paymentCost * (float)wantedQuantity;
        if (wantedItem == cash)
            value /= 100;
        rate = ((float)GameRandom(high - low + 1) + (float)low) / 100.0;
        quantity = rate * value;
        if (quantity < 1)
            quantity = 1;
        if (held[payment] > quantity || (payment != oxen && held[payment] == quantity))
            done = 1;
        else {
            available[payment] = 0;
            quantity = 0;
            for (i = 0; i <= cash; ++i)
                quantity += available[i];
            /* The diskette checks for a small request from a wagon with
               few supplies. Both branches still decline the trade. */
            if (!quantity) {
                done = 1;
                switch (wantedItem) {
                case oxen:
                    maximum = 2;
                    break;
                case clothes:
                    maximum = 3;
                    break;
                case ammunition:
                    maximum = 20;
                    break;
                case wheels:
                case axles:
                case tongues:
                    maximum = 1;
                    break;
                case food:
                    maximum = 100;
                    break;
                case cash:
                    maximum = 5;
                }
                if (held[oxen] <= 5 && held[clothes] <= 5 && held[ammunition] <= 20 && held[wheels] <= 1 && held[axles] <= 1 && held[tongues] <= 1 && held[food] <= 100
                    && held[cash] <= 1000 && wantedQuantity <= maximum) {
                    payment = noItem;
                } else
                    payment = noItem;
                quantity = 0;
            }
        }
    }
    if (payment == oxen)
        quantity = quantity * 2;
    else if (payment == cash)
        quantity = quantity * 100;
    priceItem = payment;
    priceQuantity = quantity;
}

void BeginTrade(void)
{
    if (!tradeOpen && displayGame->count == 1) {
        skipTrade = 1;
        QueueAction(RequestTrade);
    }
}

/* The refusal notice returns directly to the trail on OK. */
unsigned long TradeRefused(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(centerStyle, 6290);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            CloseAction(TradeRefused);
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}

/* Quote the price on the first call. On acceptance, recheck both
   carrying capacity and payment against the current wagon. */
unsigned long TradeAction(ItemHandle item, ItemEvent *event)
{
    short threshold, portrait, result, i;
    Str255 amount, wantedName, priceAmount, priceName, text;
    Purchase change;
    DatedTrade message;

    switch (event->kind) {
    case openItem:
        /* The first call sets the text substitutions before the dialog
           exists. Use one refusal threshold for solo play and another
           for a wagon train, both on a roll from 0 to 999. */
        if (!(**item).data) {
            if (displayGame->count == 1)
                threshold = 333;
            else
                threshold = 500;
            if (GameRandom(1000) <= threshold)
                noTrade = 1;
            else {
                noTrade = 0;
                SetupTrade();
                if (priceItem == noItem)
                    noTrade = 1;
                else if (priceItem == cash) {
                    priceAmount[0] = 1;
                    priceAmount[1] = '$';
                    NumToString(priceQuantity / 100, priceName);
                    AppendString(priceName, priceAmount);
                    priceName[0] = 0;
                } else {
                    /* The dialog quotes oxen by yoke and cash by dollar. */
                    if (priceItem == oxen)
                        priceQuantity /= 2;
                    NumToString(priceQuantity, priceAmount);
                    result = priceQuantity == 1 ? supplyCount : 0;
                    GetIndString(priceName, 3011, priceItem + result + 1);
                }
            }

            if (wantedItem == cash) {
                amount[0] = 1;
                amount[1] = '$';
                NumToString(wantedQuantity / 100, wantedName);
                AppendString(wantedName, amount);
                wantedName[0] = 0;
            } else {
                NumToString(wantedQuantity, amount);
                result = wantedQuantity == 1 ? supplyCount : 0;
                GetIndString(wantedName, 3011, wantedItem + result + 1);
            }
            if (noTrade)
                GetIndString(text, 2051, 1);
            else {
                GetIndString(text, 2051, 2);
                ReplaceString(priceAmountKey, text, priceAmount);
                if (priceItem == cash)
                    ReplaceString(priceUnitSpace, text, priceName);
                else
                    ReplaceString(priceUnitKey, text, priceName);
            }
            ReplaceString(wantedAmountKey, text, amount);
            if (wantedItem == cash)
                ReplaceString(wantedUnitSpace, text, wantedName);
            else
                ReplaceString(wantedUnitKey, text, wantedName);
            ParamText(text, 0, 0, 0);
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
        } else {
            /* The second call has actual controls. A refusal suppresses
               the offer controls but still displays a trader portrait. */
            if (noTrade) {
                SuspendIndexedItem(item, 4);
                SuspendIndexedItem(item, 5);
            }
            /* Frame six is omitted from the trader portraits. */
            while ((portrait = GameRandom(9)) == 6)
                ;
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6080, 16080, portrait, displayDepth, false);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 6080, 16080, 9, displayDepth, false);
        }
        return DIALOG_RESOURCE(centerStyle, 6310);

    case clickItem:
        switch (event->detail.where.h) {
        case 5:
            /* Item 5 accepts the quote. The wagon may have changed since
               the offer appeared, so check space first and payment second. */
            result = dealReady;
            switch (wantedItem) {
            case oxen:
                if (displayGame->records[displayGame->slots[localSlot]].supplies[oxen] + wantedQuantity * 2 > supplyLimits[oxen])
                    result = noRoomForOffer;
                break;
            case cash:
            case noItem:
                break;
            default:
                if (displayGame->records[displayGame->slots[localSlot]].supplies[wantedItem] + wantedQuantity > supplyLimits[wantedItem])
                    result = noRoomForOffer;
            }
            if (result == dealReady) {
                switch (priceItem) {
                case cash:
                    if (displayGame->records[displayGame->slots[localSlot]].cents < priceQuantity)
                        result = missingPayment;
                    break;
                case oxen:
                    if (displayGame->records[displayGame->slots[localSlot]].supplies[oxen] < priceQuantity * 2)
                        result = missingPayment;
                    break;
                case noItem:
                    break;
                default:
                    if (displayGame->records[displayGame->slots[localSlot]].supplies[priceItem] < priceQuantity)
                        result = missingPayment;
                }
            }

            /* Each nibble in the message identifies one side of the
               transaction. The journal orders them by sender. */
            switch (result) {
            case missingPayment:
                message.notice.kind = 76;
                message.notice.first = 255;
                message.notice.second = localSlot;
                message.notice.items = wantedItem | (priceItem << 4);
                message.notice.requested = wantedQuantity;
                message.notice.payment = priceQuantity;
                break;
            case noRoomForOffer:
                message.notice.kind = 78;
                message.notice.first = 255;
                message.notice.second = localSlot;
                message.notice.items = wantedItem | (priceItem << 4);
                message.notice.requested = wantedQuantity;
                message.notice.payment = priceQuantity;
                break;
            default:
                for (i = 0; i < supplyCount; i++)
                    change.items[i] = 0;
                if (wantedItem == cash) {
                    change.items[priceItem] = priceItem == oxen ? -priceQuantity * 2 : -priceQuantity;
                    change.cents = wantedQuantity;
                } else if (priceItem == cash) {
                    change.items[wantedItem] = wantedItem == oxen ? wantedQuantity * 2 : wantedQuantity;
                    change.cents = -priceQuantity;
                } else {
                    change.items[priceItem] = priceItem == oxen ? -priceQuantity * 2 : -priceQuantity;
                    change.items[wantedItem] = wantedItem == oxen ? wantedQuantity * 2 : wantedQuantity;
                    change.cents = 0;
                }
                change.slot = localSlot;
                change.command = 20;
                SendMessage(2, displayGame->host, &change, sizeof(change), true);
                message.notice.kind = 79;
                message.notice.first = localSlot;
                message.notice.second = 255;
                message.notice.items = priceItem | (wantedItem << 4);
                message.notice.requested = priceQuantity;
                message.notice.payment = wantedQuantity;
            }
            message.year = displayGame->year;
            message.month = displayGame->month;
            message.day = displayGame->day;
            SendMessage(0, broadcast, &message, sizeof(message), true);
            break;
        case 4:
            break;
        }
        OpenTrail();
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* An individual game queues the trader immediately. In a wagon train
   the request goes to the model and the other travelers. */
unsigned long RequestTrade(ItemHandle item, ItemEvent *event)
{
    short quantity;
    Record *party;
    long value;
    Str255 text;
    DatedTrade message;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 4, RadioUPanel, DIALOG_RESOURCE(centerStyle, 6121));
            wantedItem = 0;
        } else {
            GetIndString(text, 3015, 3);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 2, 2, 1, 1, 4, 0, 0);
        }
        return DIALOG_RESOURCE(centerStyle, 6120);
    case clickItem:
        switch (event->detail.where.h) {
        case 4:
            /* The list is one-based. */
            wantedItem = event->detail.where.v - 1;
            break;
        case 1:
            ItemText(item, 3, text);
            StringToNum(text, &value);
            if (value < 0)
                wantedQuantity = 0;
            else
                wantedQuantity = value;
            /* Cash travels in cents. For oxen keep the request in yokes
               and double only the count used to check carrying capacity. */
            switch (wantedItem) {
            case cash:
                wantedQuantity *= 100;
                break;
            case oxen:
                quantity = wantedQuantity * 2;
                break;
            default:
                quantity = wantedQuantity;
            }
            if (wantedQuantity > 0 && wantedItem != noItem) {
                party = &displayGame->records[displayGame->slots[localSlot]];
                switch (wantedItem) {
                case cash:
                case noItem:
                    break;
                default:
                    if (quantity + party->supplies[wantedItem] > supplyLimits[wantedItem]) {
                        if (wantedItem == oxen)
                            GetIndString(text, 3015, 21);
                        else
                            GetIndString(text, 3015, 4);
                        ParamText(text, 0, 0, 0);
                        QueueAction(TradeRefused);
                        return 1;
                    }
                }
                /* Send the request to the host and a separate dated record
                   to every journal. A local trade goes straight to the quote. */
                if (!skipTrade) {
                    SendModelCommand(1, (unsigned char)wantedItem, wantedQuantity);
                    message.year = displayGame->year;
                    message.month = displayGame->month;
                    message.day = displayGame->day;
                    message.notice.kind = 71;
                    message.notice.first = 0;
                    message.notice.second = localSlot;
                    message.notice.items = wantedItem;
                    message.notice.requested = wantedQuantity;
                    message.notice.payment = 0;
                    SendMessage(0, broadcast, &message, sizeof(message), true);
                }
            } else {
                GetIndString(text, 3015, 13);
                ParamText(text, 0, 0, 0);
                QueueAction(TradeRefused);
                return 1;
            }
            RestoreDialogKeys();
            if (skipTrade)
                QueueAction(TradeAction);
            else
                OpenTrail();
            break;
        case 2:
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}
