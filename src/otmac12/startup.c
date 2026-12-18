/* Choosing a party, announcing the game and setting the departure date. */
#include <Dialogs.h>
#include <Menus.h>
#include <Events.h>
#include <SegLoad.h>
#include <ToolUtils.h>
#include "items.h"
#include "wagon.h"

#pragma segment Startup

enum { maxPlayers = 32, maxListings = 60, maxWagons = 30, broadcast = 255 };
enum { lobbyPacket = 6, listingLifetime = 2250, announcementTimeout = 300 };
/* Announcement states are unsigned bytes in the lobby packet. */
#define idle 0U
#define leaving 1U
#define choosingParty 2U
#define outfitting 3U
#define readyToTravel 4U
enum { continueButton = 1, leaderField = 2,
       firstCompanion = 3, backdrop = 7, occupationList, helpButton,
       firstPortrait = 13 };
enum { occupationBanker = 0, suggestedNames = 3006, gameMenu = 1001 };
enum { dialogStyle = 0x010d, helpDialogStyle = 0x020d };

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

/* The 118-byte broadcast carries seven quantities and five names.
   Slot zero is the leader. The other names go into the wagon record. */
typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[supplyCount];
    Str15 gameName;
    Str15 names[5];
} LobbyMessage;

/* The 16-byte packet header identifies the sender by node and route. */
typedef struct {
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
} Fragment;

typedef struct {
    unsigned char sender, status;
    short route;
    long lastSeen;
    Str15 name, gameName;
} LobbyEntry;

Model *displayGame, *game, *savedGame;
ConfigSettings settings;
unsigned char sender, players;
short senderRoute;
LobbyMessage lobby;
long playerSeen[maxPlayers];
long lobbyTime;
unsigned char lobbyCount;
LobbyEntry listings[maxListings];

short sessionState, activityDepth;
short limitEditWidth, editWidth;
short journeyIndex;
unsigned short storeMode;
short displayDepth = 1;
ItemStyle welcomeStyle = {6322, bold, srcOr, 14, 0};
ItemStyle helpStyle = {6322, bold, srcOr, 12, 0};
/* Starting balances by occupation, in cents. */
long startingCash[8] = {
    160000, 80000, 80000, 120000, 40000, 120000, 80000, 40000
};

Boolean FindService(void);
void InitJournal(void);
void LoadConfiguration(void);
void PktAddFilter(unsigned char kind, void (*receive)(Ptr));
void RemoveHandler(unsigned char kind);
long SendMessage(unsigned char kind, unsigned char recipient, short route, void *data,
                 short length, Boolean flag);
void ReceiveLobby(Ptr bytes);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
pascal Boolean SameString(const unsigned char *first, const unsigned char *second);

void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void SetDialogKeys(ItemHandle item, short button, short accept, short cancelItem,
                   short restrictEntry, short digits, short fields, short mode);
void ClearDialogKeys(void);
void SetItemAlignment(ItemHandle item, short index, short value);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
void SetItemText(ItemHandle item, short index, Str255 text);
void ItemText(ItemHandle item, short index, Str255 text);

unsigned long Welcome(ItemHandle, ItemEvent *);
unsigned long SignUp(ItemHandle, ItemEvent *);
unsigned long ChooseDeparture(ItemHandle, ItemEvent *);
unsigned long PatternItem(ItemHandle, ItemEvent *);
unsigned long ChoiceList(ItemHandle, ItemEvent *);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
unsigned long BuySupplies(ItemHandle, ItemEvent *);

short GameRandom(short limit);
void CopyModel(Model *model, Model *copy);
void InitTravel(void);
short RollTemperature(void);
void OpenTrail(void);

/* Reset the available games and both copies of the wagon roster
   before opening the welcome panel. */
void EnterLobby(void)
{
    short i;
    MenuHandle menu;
    Record *display, *party;

    FindService();
    InitJournal();
    UnloadSeg((Ptr)InitJournal);
    sessionState = 1;
    menu = GetMHandle(gameMenu);
    EnableItem(menu, 6);
    DisableItem(menu, 1);
    activityDepth = 0;
    game->count = 0;
    game->host = 255;
    displayGame->host = 255;
    game->hostRoute = 0;
    displayGame->hostRoute = 0;
    game->flags = 0;
    displayGame->flags = 0;
    lobby.gameName[0] = 0;
    lobbyTime = TickCount();
    for (i = 0; i < maxListings; ++i) {
        listings[i].status = 0;
        listings[i].sender = 0;
        listings[i].route = 0;
        listings[i].name[0] = 0;
        listings[i].gameName[0] = 0;
    }
    display = displayGame->records;
    party = game->records;
    for (i = 0; i < maxRecords; ++i, ++display, ++party) {
        game->slots[i] = 255;
        display->recipient = 255;
        display->route = 0;
        party->recipient = 255;
        party->route = 0;
    }
    lobbyCount = 0;
    players = 0;
    PktAddFilter(lobbyPacket, ReceiveLobby);
    lobby.status = choosingParty;
    QueueAction(Welcome);
}

/* Announce departure before removing the kind 6 callback.
   Both copies of the model go idle. */
void LeaveLobby(void)
{
    MenuHandle menu;

    lobby.status = leaving;
    SendMessage(lobbyPacket, broadcast, 0, &lobby, sizeof(lobby), false);
    lobby.status = idle;
    RemoveHandler(lobbyPacket);
    displayGame->flags = 0;
    game->flags = 0;
    menu = GetMHandle(gameMenu);
    EnableItem(menu, 7);
}

/* Refresh the lobby announcement and drop entries older than
   2,250 ticks. Player slots and game listings have separate clocks.
   A listing moved into an expired slot waits for the next scan. */
void UpdateLobby(void)
{
    short i, last;
    long now, deadline;

    now = TickCount();
    /* Only values above 2 act as timestamps. Starting a local trip
       sets lobbyTime to 1, which must survive this timeout check. */
    if (lobbyTime > 2 && now > lobbyTime + announcementTimeout)
        lobbyTime = 0;
    for (i = game->count - 1; i >= 0; --i) {
        if (now > playerSeen[i] + listingLifetime) {
            last = game->count - 1;
            if (i != last) {
                playerSeen[i] = playerSeen[last];
                game->records[i] = game->records[last];
            }
            --game->count;
            playerSeen[last] = 0;
            game->records[last].recipient = 255;
            game->records[last].route = 0;
        }
    }
    for (i = 0; i < lobbyCount; ++i) {
        deadline = listings[i].lastSeen + listingLifetime;
        if (now > deadline) {
            --lobbyCount;
            if (i != lobbyCount)
                listings[i] = listings[lobbyCount];
            listings[lobbyCount].status = 0;
            listings[lobbyCount].sender = 0;
            listings[lobbyCount].route = 0;
            listings[lobbyCount].name[0] = 0;
            listings[lobbyCount].gameName[0] = 0;
        }
    }
    SendMessage(lobbyPacket, broadcast, 0, &lobby, sizeof(lobby), false);
}

/* A listing is identified by its sender and route. A player in the
   selected game also has a wagon record with the party and supplies. */
void ReceiveLobby(Ptr bytes)
{
    short i, j, slot;
    Fragment *header;
    LobbyMessage *update;
    Record *party;

    header = (Fragment *)bytes;
    update = (LobbyMessage *)(bytes + sizeof(Fragment));
    slot = -1;
    for (i = 0; i < lobbyCount; ++i) {
        if (header->source == listings[i].sender &&
            header->sourceRoute == listings[i].route) {
            slot = i;
            break;
        }
    }
    if (slot > -1) {
        if (update->status < choosingParty) {
            /* Fill the vacant listing with the last one. Its old slot
               must be cleared even when it was the one being removed. */
            --lobbyCount;
            if (slot != lobbyCount)
                listings[slot] = listings[lobbyCount];
            listings[lobbyCount].status = 0;
            listings[lobbyCount].sender = 0;
            listings[lobbyCount].route = 0;
            listings[lobbyCount].name[0] = 0;
            listings[lobbyCount].gameName[0] = 0;
            return;
        }
        listings[slot].status = update->status;
        listings[slot].lastSeen = TickCount();
        if (update->status >= outfitting) {
            CopyString(update->gameName, listings[slot].gameName);
            CopyString(update->names[0], listings[slot].name);
        } else {
            listings[slot].name[0] = 0;
            listings[slot].gameName[0] = 0;
        }
    } else {
        if (update->status < choosingParty)
            return;
        if (lobbyCount < maxListings) {
            slot = lobbyCount;
            listings[slot].sender = header->source;
            listings[slot].route = header->sourceRoute;
            listings[slot].status = update->status;
            listings[slot].lastSeen = TickCount();
            listings[slot].name[0] = 0;
            listings[slot].gameName[0] = 0;
            ++lobbyCount;
        }
    }
    /* An announcement from a player still choosing a party refreshes
       the lobby immediately. Once outfitting begins, the game name
       determines which announcements belong to this journey. */
    switch (update->status) {
    case choosingParty:
        lobbyTime = TickCount();
        break;
    case outfitting:
        if (SameString(lobby.gameName, update->gameName))
            lobbyTime = TickCount();
        break;
    case readyToTravel:
        if (lobby.status >= outfitting && SameString(lobby.gameName, update->gameName)) {
            /* The game rechecks the incoming status after the call
               even though this branch handles ready wagons. */
            if (update->status == outfitting)
                lobbyTime = TickCount();
            /* The message carries a complete wagon. The game roster has its
               own order, so find the sender and route again there. */
            slot = -1;
            party = game->records;
            for (i = 0; i < game->count; ++i, ++party) {
                if (header->source == party->recipient &&
                    header->sourceRoute == party->route) {
                    slot = i;
                    break;
                }
            }
            if (slot < 0) {
                if (game->count < maxWagons)
                    ++game->count;
                else {
                    /* A full roster only accepts a lower sender number.
                       The original scans every slot and replaces slot 1. */
                    party = game->records;
                    for (i = 0; i < maxRecords; ++i, ++party)
                        if (header->source > party->recipient)
                            return;
                    i = 1;
                    party = &game->records[1];
                }
            }
            playerSeen[i] = lobbyTime;
            CopyString(update->names[0], game->leaderNames[i]);
            for (j = 0; j < 4; ++j)
                CopyString(update->names[j + 1], party->names[j]);
            party->occupation = update->occupation;
            party->cents = update->cents;
            for (j = 0; j < supplyCount; ++j)
                party->supplies[j] = update->supplies[j];
            party->living = update->living;
            party->recipient = header->source;
            party->route = header->sourceRoute;
        }
        break;
    }
}

/* The welcome panel opens the registration form on Continue. */
unsigned long Welcome(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, 0, 1, 0, 0);
        } else
            (**item).attributes = welcomeStyle;
        return DIALOG_RESOURCE(dialogStyle, 9220);
    case clickItem:
        switch (event->detail.where.h) {
        case continueButton:
            CloseAction(Welcome);
            QueueAction(SignUp);
            break;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* A missing leader name opens a temporary panel above the form.
   The -1 arguments leave the existing input restrictions unchanged. */
unsigned long NameRequired(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemAlignment(item, 2, 1);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(helpDialogStyle, 9019);
    case clickItem:
        ClearDialogKeys();
        CloseAction(NameRequired);
        break;
    }
    return 1;
}

/* Use the help text style on the overlay. Install its dismissal
   button once the controls exist, leaving the input limits unchanged. */
unsigned long OccupationHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        (**item).attributes = helpStyle;
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(helpDialogStyle, 9021);
    case clickItem:
        ClearDialogKeys();
        CloseAction(OccupationHelp);
        break;
    }
    return 1;
}

/* Item 2 is the wagon leader. Items 3 to 6 hold optional companions.
   Compact the accepted names so a blank field never creates a gap. */
unsigned long SignUp(ItemHandle item, ItemEvent *event)
{
    short i, j, swap;
    short order[10];
    Str255 text;
    Record *party;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            LoadConfiguration();
            SetItemHandler(item, backdrop, PatternItem, (unsigned long)&qd.gray);
            SetItemHandler(item, occupationList, ChoiceList, DIALOG_RESOURCE(dialogStyle, 9022));
            for (i = 0, j = 0; i < 4; ++i) {
                if (i > 0)
                    j = i + 1;
                SetItemHandler(item, i + firstPortrait, DisplayPicture, 0);
                SetItemPicture(item, i + firstPortrait, 9010, 19010, j, displayDepth, false);
            }
            /* The enabled count is discarded. Continue searches the
               slots again to locate the selected journey. */
            j = 0;
            for (i = 0; i < 8; ++i)
                if (settings.journeyEnabled[i])
                    ++j;
            lobby.occupation = occupationBanker;
            journeyIndex = 0;
            /* Shuffle the ten suggested names, then take entries
               one through four, leaving entry zero unused. */
            for (i = 0; i < 10; ++i)
                order[i] = i;
            for (i = 0; i < 10; ++i) {
                j = GameRandom(10);
                swap = order[i];
                order[i] = order[j];
                order[j] = swap;
            }
            for (i = 1; i < 5; ++i) {
                GetIndString(text, suggestedNames, order[i] + 1);
                SetItemText(item, i + 2, text);
            }
        }
        ClearDialogKeys();
        limitEditWidth = 1;
        editWidth = 117;
        return DIALOG_RESOURCE(dialogStyle, 9020);
    case clickItem:
        switch (event->detail.where.h) {
        case helpButton:
            QueueAction(OccupationHelp);
            break;
        case occupationList:
            lobby.occupation = event->detail.where.v - 1;
            break;
        case continueButton:
            /* The journey supplies a name. The selected occupation
               in lobby.occupation independently sets the starting cash. */
            for (i = 0; i < 8; ++i) {
                if (settings.journeyEnabled[i])
                    --journeyIndex;
                if (journeyIndex < 0)
                    break;
            }
            journeyIndex = i;
            ItemText(item, leaderField, text);
            if (text[0] >= 1 && text[0] <= 15) {
                game->count = 1;
                CopyString(text, lobby.names[0]);
                CopyString(text, game->leaderNames[0]);
                lobby.living = 1;
                party = game->records;
                /* Leave out blank or overlong names. The lobby includes the
                   leader in slot zero, while the wagon stores companions only. */
                for (i = 0, j = 1; i < 4; ++i) {
                    ItemText(item, i + firstCompanion, text);
                    if (text[0] >= 1 && text[0] <= 15) {
                        CopyString(text, party->names[j - 1]);
                        CopyString(text, lobby.names[j++]);
                        ++lobby.living;
                    }
                }
                party->living = lobby.living;
                party->occupation = lobby.occupation;
                for (j = 0; j < supplyCount; ++j)
                    party->supplies[j] = lobby.supplies[j];
                party->recipient = sender;
                party->route = senderRoute;
                lobby.cents = startingCash[lobby.occupation];
                party->cents = lobby.cents;
                CopyString(settings.journeyNames[journeyIndex], lobby.gameName);
                CopyString(settings.journeyNames[journeyIndex], game->gameName);
                playerSeen[0] = lobbyTime = TickCount();
                storeMode = 1;
                limitEditWidth = 0;
                lobby.status = outfitting;
                QueueAction(BuySupplies);
            } else
                QueueAction(NameRequired);
            break;
        }
        break;
    }
    return 1;
}

/* The local player is the sole wagon and the host. Keep a saved
   copy before marking the live game and display as active. */
void StartLocalJourney(void)
{
    Record *party;
    short i;

    lobby.status = idle;
    RemoveHandler(lobbyPacket);
    lobbyTime = 1;
    game->captain = 255;
    game->month = 3;
    game->day = 1;
    displayGame->flags = 0;
    displayGame->host = 255;
    displayGame->hostRoute = 0;
    InitTravel();
    displayGame->records[0].recipient = sender;
    displayGame->records[0].route = senderRoute;
    game->records[0].recipient = sender;
    game->records[0].route = senderRoute;
    party = game->records;
    for (i = 0; i < supplyCount; ++i)
        party->supplies[i] = lobby.supplies[i];
    party->cents = lobby.cents;
    game->count = 1;
    game->slotCount = 1;
    game->recordCount = 1;
    game->host = sender;
    game->hostRoute = senderRoute;
    game->captain = 255;
    CopyModel(game, displayGame);
    CopyModel(game, savedGame);
    game->flags = 1;
    displayGame->flags = 1;
    QueueAction(ChooseDeparture);
}

/* Button 1 means March (month 3), so subtracting 1 - 3 gives the
   calendar month. Each month through August starts one 100-unit
   rain band lower. Only March also starts with snow. */
unsigned long ChooseDeparture(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    enum { monthButtonOffset = 1 - 3 };
    MenuHandle menu;

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(dialogStyle, 9080);
    case clickItem:
        game->month = event->detail.where.h - monthButtonOffset;
        if (game->month == 3)
            game->totalSnow = GameRandom(1200);
        game->totalRain = (8 - game->month) * 100 + GameRandom(100);
        game->weather = 0;
        game->temperature = RollTemperature();
        displayGame->startMonth = displayGame->month = game->startMonth = game->month;
        game->day = 1;
        displayGame->startDay = displayGame->day = game->startDay = game->day;
        OpenTrail();
        sessionState = 2;
        menu = GetMHandle(gameMenu);
        EnableItem(menu, 4);
        EnableItem(menu, 2);
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        break;
    }
    return 1;
}
