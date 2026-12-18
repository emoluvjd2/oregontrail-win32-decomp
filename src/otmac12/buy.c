/* Outfitting the wagon in Independence and at stores along the trail.
   This edition tracks seven supplies. Every quantity in the wagon is in
   individual units even when the store sells a pair or a box. */
#include <Dialogs.h>
#include <Events.h>
#include <Resources.h>
#include <ToolUtils.h>
#include "items.h"
#include "wagon.h"

#pragma segment Buy

enum { storePicture = 1, orderPanel = 13, buyButton = 15, helpButton,
       firstQuantity, priceColumn = 24, cancelButton, stockColumn = 27 };
enum { broadcast = 255 };
enum { oxenPerYoke = 2, roundsPerBox = 20 };
enum { enterStore = 7, leaveStore = 8, buyGoods = 20, purchaseNotice = 67 };
enum { landmarkNames = 3002, supplyNames = 3011, storeStrings = 3016 };
enum { storeStyle = 0x010d, noticeStyle = 0x020d };

typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[supplyCount];
    Str15 gameName;
    Str15 names[5];
} LobbyMessage;

typedef struct {
    unsigned char command, slot;
    short items[supplyCount];
    long cents;
} Purchase;

/* The journal notice packs small quantities into bytes. Ammunition
   and food need words. The host's inventory update uses full words. */
typedef struct {
    unsigned char kind, slot, oxen, clothes, wheels, axles;
    short stock, food;
    long cents;
    unsigned char tongues;
} SupplyNotice;

typedef struct {
    unsigned short year;
    unsigned char month, day;
    SupplyNotice supplies;
} DatedSupplies;

Model *displayGame;
LobbyMessage lobby;
long lobbyTime;
short activityDepth;
/* Nonzero while outfitting a new party, zero at later stops. */
unsigned short storeMode;
short activeDigits, displayDepth = 1;
unsigned char localSlot;

/* Capacity is measured in wagon units. For example, 40 oxen are
   20 yokes and 1,980 rounds are 99 boxes. Prices are cents per selling
   unit. Independence is landmark -1 and uses the first percentage. */
unsigned short supplyLimits[] = {40, 50, 1980, 3, 3, 3, 2000};
unsigned short basePrices[] = {2000, 1000, 200, 1000, 1000, 1000, 20};
unsigned char storePercent[] = {
    100, 100, 100, 125, 125, 150, 150, 150, 175,
    175, 175, 200, 200, 225, 250, 250, 250, 250
};
short order[supplyCount], orderAmount;
unsigned char orderItem;
unsigned char noMore[2] = "\p";

pascal void AppendString(Str255 suffix, Str255 text);
pascal void NumToString(long number, Str255 text);
pascal void StringToNum(Str255 text, long *number);
void FormatMoney(long cents, Str255 text);
void FormatAmount(long value, Str255 text);
void OpenTrail(void);
void StartLocalJourney(void);
long SendMessage(unsigned char kind, unsigned char recipient, short route, void *data,
                 short length, Boolean flag);
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void RestoreDialogKeys(void);
void ClearDialogKeys(void);
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void SetItemAction(ItemHandle item, short index, ItemAction action);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
void SuspendIndexedItem(ItemHandle item, short index);
void ApplyItemStyle(ItemHandle item, short index, const ItemStyle *style);
short UseItemStyle(ItemHandle item, ItemStyle *style);
long FieldNumber(ItemHandle item);
void ItemText(ItemHandle item, short index, Str255 text);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);

unsigned long NeedFunds(ItemHandle, ItemEvent *);
unsigned long NeedOxenOrFood(ItemHandle, ItemEvent *);
unsigned long OrderPanel(ItemHandle, ItemEvent *);
void DrawOrder(ItemHandle item);
unsigned long StoreHelp(ItemHandle, ItemEvent *);
unsigned long StoreField(ItemHandle, ItemEvent *);
unsigned long DrawPrices(ItemHandle, ItemEvent *);
unsigned long DrawStock(ItemHandle, ItemEvent *);
unsigned long TooMuch(ItemHandle, ItemEvent *);

/* DITL 9030 serves both the first store and later stops. At startup
   the accepted order becomes the wagon's initial inventory. Later
   purchases send the host a change in supplies and cash. */
unsigned long BuySupplies(ItemHandle item, ItemEvent *event)
{
    Str255 text, place, heading;
    long quantity;
    ItemStyle style;
    Purchase purchase;
    DatedSupplies notice;
    Record *party;
    short i, have;
    long balance;
    Boolean rejected;

    switch (event->kind) {
    case openItem:
        style.font = 6322;
        style.size = 12;
        style.mode = srcCopy;
        style.alignment = 0;
        if ((**item).data) {
            style.face = bold;
            /* DITL 9030 puts the quantity and item headings at 28 and
               29. Right-align the money fields and stock heading. */
            ApplyItemStyle(item, 28, &style);
            ApplyItemStyle(item, 29, &style);
            style.alignment = -1;
            ApplyItemStyle(item, 10, &style);
            ApplyItemStyle(item, 11, &style);
            ApplyItemStyle(item, 12, &style);
            ApplyItemStyle(item, 26, &style);
            ApplyItemStyle(item, 14, &style);
            /* Items 17 through 23 are quantity fields in supply order.
               StoreField limits the digits accepted by each field. */
            for (i = 0; i < supplyCount; ++i)
                SetItemAction(item, i + firstQuantity, StoreField);
            style.face = bold;
            style.alignment = 1;
            style.size = 14;
            ApplyItemStyle(item, 2, &style);
            SetItemHandler(item, stockColumn, DrawStock, 0);
            SetItemHandler(item, orderPanel, OrderPanel, 0);
            SetItemHandler(item, priceColumn, DrawPrices, 0);
            if (storeMode)
                SetDialogKeys(0, 0, 0, 0, 1, 2, 7, 0);
            else
                SetDialogKeys(0, 0, 0, 2, 1, 2, 7, 0);
            /* Every stop uses the same pair of store pictures. */
            SetItemHandler(item, storePicture, DisplayPicture, 0);
            SetItemPicture(item, storePicture, 9030, 19030, 0, displayDepth, false);
            if (storeMode)
                SuspendIndexedItem(item, cancelButton);
            else
                SuspendIndexedItem(item, helpButton);
        } else {
            style.face = normal;
            (**item).attributes = style;

            /* An order at a trail stop uses the current wagon balance.
               Before departure the money still belongs to the lobby record. */
            if (!storeMode) {
                ++activityDepth;
                SendModelCommand(enterStore, 0, 0, 0);
                FormatMoney(displayGame->records[displayGame->slots[localSlot]].cents, text);
                if (displayGame->landmark == -1)
                    GetIndString(place, storeStrings, 2);
                else
                    GetIndString(place, landmarkNames, displayGame->landmark + 2);
                GetIndString(heading, storeStrings, 4);
            } else {
                FormatMoney(lobby.cents, text);
                GetIndString(place, storeStrings, 2);
                GetIndString(heading, storeStrings, 3);
            }
            ParamText(place, text, heading, 0);
        }
        return DIALOG_RESOURCE(storeStyle, 9030);
    case clickItem:
        /* The startup store offers Help in place of Cancel. */
        switch (event->detail.where.h) {
        case helpButton:
            QueueAction(StoreHelp);
            break;
        case cancelButton:
            OpenTrail();
            break;
        case buyButton:
            /* Read the fields again in case the timer has not yet
               seen the last edit. Check each line in dialog order. */
            rejected = false;
            if (storeMode)
                balance = lobby.cents;
            else {
                party = &displayGame->records[displayGame->slots[localSlot]];
                balance = party->cents;
            }
            for (i = 0; i < supplyCount; ++i) {
                ItemText(item, i + firstQuantity, text);
                StringToNum(text, &quantity);
                if (storeMode) {
                    balance -= basePrices[i] * quantity;
                    if ((i == oxen && !quantity) || (i == food && !quantity)) {
                        rejected = true;
                        QueueAction(NeedOxenOrFood);
                        break;
                    }
                } else
                    balance -= basePrices[i] * quantity * storePercent[displayGame->landmark + 1] / 100;
                if (balance < 0) {
                    rejected = true;
                    QueueAction(NeedFunds);
                    break;
                }

                /* The store charges by yoke and box. Check wagon capacity
                   in individual oxen and rounds after computing the price. */
                if (i == oxen)
                    quantity *= oxenPerYoke;
                else if (i == ammunition)
                    quantity *= roundsPerBox;
                if (storeMode)
                    have = 0;
                else
                    have = party->supplies[i];
                if (quantity + have > supplyLimits[i]) {
                    rejected = true;
                    orderItem = i;
                    if (i == oxen)
                        orderAmount = quantity / oxenPerYoke;
                    else
                        orderAmount = quantity;
                    QueueAction(TooMuch);
                    break;
                }
                if (storeMode)
                    lobby.supplies[i] = quantity;
                else
                    purchase.items[i] = quantity;
            }
            if (!rejected) {
                if (storeMode) {
                    lobby.cents = balance;
                    /* Only a complete opening order may start the journey.
                       The lobby now has both the supplies and the cash left over. */
                    lobby.status = 4;
                    lobbyTime = TickCount();
                    StartLocalJourney();
                } else {
                    /* The journal gets quantities. Only the host gets
                       the cash adjustment, as a signed difference. */
                    if (balance != party->cents) {
                        notice.year = displayGame->year;
                        notice.month = displayGame->month;
                        notice.day = displayGame->day;
                        notice.supplies.kind = purchaseNotice;
                        notice.supplies.slot = localSlot;
                        /* The original fills in the balance here and
                           clears it before sending the journal notice. */
                        notice.supplies.cents = balance;
                        notice.supplies.oxen = purchase.items[oxen];
                        notice.supplies.clothes = purchase.items[clothes];
                        notice.supplies.stock = purchase.items[ammunition];
                        notice.supplies.wheels = purchase.items[wheels];
                        notice.supplies.axles = purchase.items[axles];
                        notice.supplies.tongues = purchase.items[tongues];
                        notice.supplies.food = purchase.items[food];
                        notice.supplies.cents = 0;
                        SendMessage(0, broadcast, 0, &notice, sizeof(notice), true);
                        purchase.cents = balance - party->cents;
                        purchase.slot = localSlot;
                        purchase.command = buyGoods;
                        SendMessage(2, displayGame->host, displayGame->hostRoute,
                                    &purchase, sizeof(purchase), true);
                    }
                    OpenTrail();
                }
            }
            break;
        }
        break;
    case closeItem:
        ClearDialogKeys();
        if (!storeMode) {
            SendModelCommand(leaveStore, 0, 0, 0);
            --activityDepth;
        }
        break;
    }
    return 1;
}

/* DITL 9032 and 9035 report distinct reasons a purchase cannot
   complete. The single OK button restores the store's bindings. */
unsigned long NeedFunds(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        return DIALOG_RESOURCE(noticeStyle, 9032);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(NeedFunds);
        break;
    }
    return 1;
}

/* The opening order needs at least one yoke of oxen and some food. */
unsigned long NeedOxenOrFood(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        return DIALOG_RESOURCE(noticeStyle, 9035);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(NeedOxenOrFood);
        break;
    }
    return 1;
}

/* While the order is visible, poll its seven edit fields every
   15 ticks. A changed quantity invalidates the line totals. */
unsigned long OrderPanel(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    long amount;
    short i;
    Boolean changed;
    unsigned long handled = 1;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            for (i = 0; i < supplyCount; ++i)
                order[i] = 0;
        }
        break;
    case tickItem:
        if (!(**item).suspendCount) {
            changed = false;
            for (i = 0; i < supplyCount; ++i) {
                ItemText((**item).parent, i + firstQuantity, text);
                StringToNum(text, &amount);
                if (order[i] != amount) {
                    changed = true;
                    order[i] = amount;
                }
            }
            if (changed)
                DrawOrder(item);
        }
        break;
    case drawItem:
        DrawOrder(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

/* Truncate to cents after multiplying each whole line by the local
   markup. Erase only the space to the left of the new amount. */
void DrawOrder(ItemHandle item)
{
    Rect bounds;
    Str255 text, amount;
    ItemStyle saved;
    short i;
    long cost, total;

    UseItemStyle(item, &saved);
    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    total = 0;
    bounds.left = 0;
    for (i = 0; i < supplyCount; ++i) {
        if (i == 0) {
            text[0] = 1;
            text[1] = '$';
        } else
            text[0] = 0;
        if (storeMode)
            cost = basePrices[i] * order[i];
        else
            cost = basePrices[i] * order[i] * storePercent[displayGame->landmark + 1] / 100;
        FormatMoney(cost, amount);
        AppendString(amount, text);
        bounds.right = 52 - StringWidth(text);
        bounds.bottom = i * 18 + 13;
        bounds.top = bounds.bottom - 13;
        EraseRect(&bounds);
        MoveTo(bounds.right, bounds.bottom - 2);
        DrawString(text);
        total += cost;
    }
    text[0] = 1;
    text[1] = '$';
    FormatMoney(total, amount);
    AppendString(amount, text);
    bounds.right = 52 - StringWidth(text);
    bounds.bottom = 139;
    bounds.top = bounds.bottom - 13;
    EraseRect(&bounds);
    MoveTo(bounds.right, bounds.bottom - 2);
    DrawString(text);
    SetOrigin(0, 0);
    UseItemStyle(0, &saved);
}

/* Give the help panel the keyboard until a click returns control to the order form. */
unsigned long StoreHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        return DIALOG_RESOURCE(noticeStyle, 9031);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(StoreHelp);
        break;
    }
    return 1;
}

/* The first three quantities accept two digits, replacement parts
   one digit and food four. FieldNumber counts only editable items.
   The callback always receives an event. Tell MPW it is unused here. */
unsigned long StoreField(ItemHandle item, ItemEvent *event)
{
#pragma unused(event)
    long field;

    field = FieldNumber(item);
    if (field == 7)
        activeDigits = 4;
    else if (field > 3 && field < 7)
        activeDigits = 1;
    else
        activeDigits = 2;
    return 1;
}

/* Show the price of one selling unit at this stop. DrawOrder applies
   the same percentage to a whole line before rounding down to cents.
   Each row is 18 pixels high and only the first shows a dollar sign. */
unsigned long DrawPrices(ItemHandle item, ItemEvent *event)
{
    ItemStyle saved;
    Str255 text, amount;
    short i, left;

    if (event->kind == drawItem) {
        UseItemStyle(item, &saved);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        for (i = 0; i < supplyCount; ++i) {
            if (i == 0) {
                text[0] = 1;
                text[1] = '$';
            } else
                text[0] = 0;
            if (storeMode)
                FormatMoney(basePrices[i], amount);
            else
                FormatMoney(basePrices[i] * storePercent[displayGame->landmark + 1] / 100, amount);
            AppendString(amount, text);
            left = 62 - StringWidth(text);
            MoveTo(left, i * 18 + 11);
            DrawString(text);
        }
        SetOrigin(0, 0);
        UseItemStyle(0, &saved);
        return 1;
    }
    return 0;
}

/* The first store shows the purchase limits. Later stores show
   current inventory converted to the displayed selling units. */
unsigned long DrawStock(ItemHandle item, ItemEvent *event)
{
    ItemStyle saved;
    Str255 text;
    Record *party;
    short i, quantity, left;

    if (event->kind == drawItem) {
        UseItemStyle(item, &saved);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        party = &displayGame->records[displayGame->slots[localSlot]];
        for (i = 0; i < supplyCount; ++i) {
            if (storeMode)
                quantity = supplyLimits[i];
            else
                quantity = party->supplies[i];
            /* An unpaired ox counts as a yoke. Only full boxes of
               ammunition appear in the stock column. */
            if (i == oxen)
                quantity = (quantity + 1) / oxenPerYoke;
            else if (i == ammunition)
                quantity = quantity / roundsPerBox;
            NumToString(quantity, text);
            left = 33 - StringWidth(text);
            MoveTo(left, i * 18 + 11);
            DrawString(text);
        }
        SetOrigin(0, 0);
        UseItemStyle(0, &saved);
        return 1;
    }
    return 0;
}

/* STR# 3011 holds the seven plural and seven singular supply names.
   At a trail stop insert "more" from entry 16. Oxen use the special
   grazing-space warning. */
unsigned long TooMuch(ItemHandle item, ItemEvent *event)
{
    Str255 quantity, more, name;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            FormatAmount(orderAmount, quantity);
            if (orderAmount == 1)
                GetIndString(name, supplyNames, orderItem + 8);
            else
                GetIndString(name, supplyNames, orderItem + 1);
            if (storeMode)
                ParamText(quantity, noMore, name, 0);
            else {
                GetIndString(more, supplyNames, 16);
                ParamText(quantity, more, name, 0);
            }
        }
        if ((long)orderItem == oxen)
            return DIALOG_RESOURCE(noticeStyle, 9034);
        return DIALOG_RESOURCE(noticeStyle, 9033);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(TooMuch);
        break;
    }
    return 1;
}
