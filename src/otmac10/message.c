/* The trail journal has three forms. Incoming AppleTalk messages have
   a length and date. The saved log holds variable-length events with
   date headings. The display cache holds wrapped lines for one page
   and its neighbors. Only the log and its index survive a redraw. */
#include <Dialogs.h>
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

ItemHandle FindItem(ItemHandle item, short index);
void ResumeIndexedItem(ItemHandle item, short index);

/* A temporary display record, separate from the variable-length log
   in a saved game. A wrapped entry can fill up to four lines. */
typedef struct {
    short entryIndex;
    short firstLine;
    char *data;
    unsigned char text[222];
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

void ResetMessage(Message *message);
void Lowercase(Str255 text);

#define AppendChar(text, c) ((text)[++(text)[0]] = (c))

short LastComma(const unsigned char *text);

Model *game;

Model *displayGame;

enum { broadcast = 255 };

long SendMessage(unsigned char kind, unsigned char recipient,
                 void *data, short length, Boolean flag);

typedef struct {
    unsigned short year;
    unsigned char month, day, event, detail;
} DatedEvent;

char localSlot;

/* Resource IDs for Pascal string lists. GetIndString counts from one.
   Some lists have a second version for another wagon's point of view.
   The trade and departure messages choose the wording by role. */
enum {
    journalWords = 1500, storyText = 1501,
    eventText = 1502, supplyText = 1503,
    noteText = 1504, tradeText = 1505,
    proposalText = 1506, decisionText = 1507,
    alternateEventText = 1522, alternateSupplyText = 1523,
    alternateTradeText = 1525, alternateProposalText = 1526,
    landmarkNames = 3002, paceNames = 3009,
    rationNames = 3010, supplyNames = 3011,
    monthNames = 3014, otherWagonDelays = 3019,
    localWagonDelays = 3020
};
enum { otherWagonNoteOffset = 20 };

/* The byte after the event number holds the sender's wagon slot.
   A private note adds a length-prefixed recipient list after the text. */
enum { privateNote = 118, publicNote = 119, newDay = 120, slotMask = 31 };

enum { partyGone = 44, doctorSaved = 52, illnessDeath = 54, snakeDeath = 55 };

typedef struct {
    long serial;
    short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12;
} Fragment;

Boolean AcceptSender(unsigned char source);

enum { cash = 7, noItem };

void RemoveHandler(unsigned char kind);

TEHandle modelText;

void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
void ReportError(short code, const unsigned char *routine);

Model *savedGame;

short UseItemStyle(ItemHandle item, ItemStyle *style);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemSize(ItemHandle item, short index, short value);

pascal void NumToString(long number, Str255 text);
void FormatAmount(long value, Str255 text);
pascal void AppendString(const unsigned char *suffix, Str255 text);
void FormatMoney(long cents, Str255 text);
void PktAddFilter(unsigned char kind, void (*receive)(Ptr));

typedef struct {
    char kind;
    unsigned char slot;
    Str255 text;
} WagonNote;

#define noteTextOffset ((long)&((WagonNote *)0)->text)

unsigned char nextRoutine[10] = "\pNextMsg";

char *NextMsg(char *message);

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

JournalState journalState;

void ExportMessages(TEHandle edit);

typedef struct {
    unsigned char kind, first, second;
} WagonPair;

Boolean SkipMessage(char *entry);
pascal Boolean ReplaceString(const unsigned char *key, Str255 text, const unsigned char *value);
pascal void InsertString(const unsigned char *value, Str255 text, unsigned char position);
void LeaderName(Str255 text, unsigned char slot);
void AppendSupply(Str255 text, short item, long amount);

unsigned char dateBullet[4] = "\p\245 ";

unsigned char dateComma[4] = "\p, ";

unsigned char dateEnd[4] = "\p \245";

typedef struct {
    unsigned char kind, detail;
    short year;
    char month, day;
} DateHeading;

void JournalDate(Str255 text, char *entry);

unsigned char leaderKey[4] = "\p^0", companionKey[4] = "\p^0";

unsigned char wagonKey[4] = "\p^0", personKey[4] = "\p^0";

void InsertMember(Str255 text, char detail);

unsigned char localKey[4] = "\p^6", otherKey[4] = "\p^6";

void InsertLeader(Str255 text, char detail, Boolean initial);
void WrapMessage(ItemHandle item, Message *message);

unsigned char recipientKey[4] = "\p^5", numberKey[4] = "\p^5";

unsigned char noteKey[4] = "\p^1";

void JournalNote(Str255 text, WagonNote *note);

/* A purchase records quantities in display order. The word holding
   ammunition is followed by three spare parts and one alignment byte.
   The dated packet has a four-byte prefix outside this 16-byte notice. */
typedef struct {
    unsigned char kind, slot, oxen, clothes;
    short stock;
    unsigned char wheels, axles, tongues;
    short food;
    long cents;
} SupplyNotice;

unsigned char itemsKey[4] = "\p^2";

void JournalSupplies(Str255 text, char *entry);

typedef struct {
    unsigned char kind, first, second, items;
    long requested, payment;
} TradeNotice;

unsigned char firstKey[4] = "\p^0", secondKey[4] = "\p^3";

unsigned char requestedKey[4] = "\p^2", paymentKey[4] = "\p^4";

void JournalTrade(Str255 text, char *entry);

typedef struct {
    unsigned char kind, slot, choice, reserved;
} Proposal;

unsigned char daysKey[4] = "\p^5", paceKey[4] = "\p^5";

unsigned char groupKey[4] = "\p^5", leaveKey[4] = "\p^6", ruleKey[4] = "\p^5";

void JournalProposal(Str255 text, char *entry);
void FormatMessage(ItemHandle item, char *entry, short index,
                   short *line, Message *message);

unsigned char votedKey[4] = "\p^7", totalKey[4] = "\p^5";
unsigned char weightKey[4] = "\p^5", trainKey[4] = "\p^0";

unsigned char crossingKey[4] = "\p^5", durationKey[4] = "\p^5";

unsigned char speedKey[4] = "\p^5", captainKey[4] = "\p^6", governmentKey[4] = "\p^5";

typedef struct {
    unsigned char kind, action, choice, reserved;
} Decision;

void JournalDecision(Str255 text, char *entry);

unsigned char lossCountKey[4] = "\p^7", membersEnding[4] = "\ps ";

unsigned char oneEnding[4] = "\p ", pluralKey[4] = "\p^5";

unsigned char yourWagon[6] = "\pyour", possessiveEnding[4] = "\p\325s";

unsigned char ownerKey[4] = "\p^6", partKey[4] = "\p^2", rationKey[4] = "\p^5";

unsigned char stopKey[4] = "\p^5", resumeKey[4] = "\p^6", resumedCountKey[4] = "\p^5";

unsigned char groupCountKey[4] = "\p^5";
unsigned char startKey[4] = "\p^6", startingCountKey[4] = "\p^5", vanishedKey[4] = "\p^6";

void JournalEvent(Str255 text, char *entry);

enum { journalBytes = 10240, pageLines = 8, cacheEntries = 18 };

short openedJournal, resumedJournal;
OSType documentType;

ItemHandle journalPanel, journalItem;

FontInfo journalFont;

short lineHeight;

Message *visibleEntries;

short visibleCount;

char *pendingHeading;

short pendingIndex;

unsigned long scrollTick;

struct {
    short firstLine, lastPage;
} journalPage;

ControlHandle journalBar;

short *recordOffsets, *lineOffsets;

char *journalData;

GrafPtr trailPort;

typedef struct {
    char *start, *next, *limit;
    short dropped;
} JournalQueue;

JournalQueue *activeJournal, secondQueue, firstQueue;

Boolean ReadEntry(ItemHandle item, Boolean indexed, char **entry,
                  short *index, short *line, Message *message);
void ReadRange(ItemHandle item, short first, short stop, Message *destination, short *count);
void ReadFollowing(ItemHandle item, short stop, Message *last, Message *destination, short *count);
void InitJournalPanel(ItemHandle item);
void DrawJournal(ItemHandle item, short start, short stop);
void FollowJournal(ItemHandle item);
void ClearJournal(void);
char *SaveEntry(char *packet);

typedef struct {
    short length;
    long date;
    unsigned char kind, detail;
    long headingDate;
} JournalHeading;

void AddHeading(long date);
void ProcessJournal(JournalQueue *queue);
void UpdateJournal(ItemHandle item);
void ReceiveJournal(Ptr bytes);
void TrimJournal(void);
void RebuildJournal(void);
unsigned long ScrollAction(ItemHandle item, ItemEvent *event);
void ScrollJournal(ItemHandle item, short old, short next);
void AppendEntries(ItemHandle item, short added, char *entry);

typedef struct {
    unsigned short year;
    unsigned char month, day;
    SupplyNotice supplies;
} DatedSupplies;

unsigned long JournalPanel(ItemHandle item, ItemEvent *event);

#pragma segment Message

/* A negative index marks a free display slot. Clear the line breaks
   left by its previous entry. */
void ResetMessage(Message *message)
{
    short i;

    message->entryIndex = -1;
    message->firstLine = -1;
    message->data = 0;
    message->text[0] = 0;
    message->face = normal;
    message->lineCount = 0;
    for (i = 4; i >= 0; --i)
        message->lineStart[i] = 0;
}

/* The game starts at length + 1, including the byte after the text.
   This routine expects a short label. It reads the length as signed. */
void Lowercase(Str255 text)
{
    short i;
    char *p;

    i = (char)text[0] + 1;
    p = (char *)&text[i];

    while (i) {
        *p = (*p >= 'A' && *p <= 'Z') ? *p + ('a' - 'A') : *p;
        --i;
        --p;
    }
}

/* Scan a nonempty Pascal string backward for the last comma followed by
   a space. Return its one-based position, or zero if no such pair occurs. */
short LastComma(const unsigned char *text)
{
    short i;

    i = text[0] - 1;
    text = &text[text[0]] - 1;
    for (; i > 0; --i, --text)
        if (*text == ',' && text[1] == ' ')
            break;
    return i;
}

void LoadMessageSegment(void)
{
}

/* Step over one journal entry. Message 119 carries text and 118
   also carries a Pascal-style list of recipients. Records start on
   word boundaries, including after a variable-length payload.
   The first two ranges carry stories and party events respectively. */
char *NextMsg(char *message)
{
    char *next = message;

    if (*message == newDay)
        next += sizeof(DateHeading);
    else if (*message >= 0 && *message <= 19)
        next += 2;
    else if (*message >= 20 && *message <= 62)
        next += 2;
    else if (*message >= 63 && *message <= 69)
        next += sizeof(SupplyNotice);
    else if (*message >= 70 && *message <= 84)
        next += sizeof(TradeNotice);
    else if (*message >= 85 && *message <= 95)
        next += 4;
    else if (*message >= 105 && *message <= 111)
        next += 4;
    else if (*message == publicNote) {
        next += noteTextOffset;
        next += *next + 1;
    } else if (*message == privateNote) {
        next += noteTextOffset;
        next += *next + 1;
        next += *next + 1;
    } else {
        ReportError(1, nextRoutine);
        next += 2;
    }
    if (((next - message) & 1) != 0)
        ++next;
    return next;
}

/* Keep a date heading only when the day has a visible event.
   For a private note the sender and each listed recipient see
   the entry. Other wagons skip it. */
Boolean SkipMessage(char *entry)
{
    WagonPair *pair;
    short remaining;

    if (*entry == newDay) {
        entry = NextMsg(entry);
        while (entry < journalState.endMessages) {
            if (*entry == newDay)
                break;
            if (!SkipMessage(entry))
                return false;
            entry = NextMsg(entry);
        }
        return true;
    }
    if ((*entry >= 63 && *entry <= 69 && *entry != 65) ||
        *entry == 25 || *entry == 20 || *entry == 36 ||
        *entry == 43 || *entry == 105) {
        return !(localSlot == ((unsigned char)entry[1] & slotMask));
    }
    if (*entry >= 106 && *entry <= 109 && (unsigned char)entry[1] == 130) {
        return ((unsigned char)entry[2] & slotMask) != localSlot;
    }
    /* Events 71 and 72 are public. Event 80 is shown to the
       other wagons. The rest are visible to the pair involved. */
    if (*entry >= 70 && *entry <= 84) {
        pair = (WagonPair *)entry;
        if (*entry == 71 || *entry == 72 ||
            (*entry == 80 && pair->first != localSlot && pair->second != localSlot) ||
            (*entry != 80 && (pair->first == localSlot || pair->second == localSlot)))
            return false;
        return true;
    }
    if (*entry == privateNote) {
        if (localSlot == ((unsigned char)entry[1] & slotMask))
            return false;
        entry += noteTextOffset;
        entry += *entry + 1;
        remaining = *entry++;
        while (remaining--) {
            if (*entry++ == localSlot)
                return false;
        }
        return true;
    }
    return false;
}

/* The seven singular units follow the seven plural forms.
   Cash already includes cents. */
void AppendSupply(Str255 text, short item, long amount)
{
    Str255 label = "";

    if (amount != 0) {
        if (text[0] != 0) {
            GetIndString(label, journalWords, 8);
            AppendString(label, text);
        }
        /* Entry 15 follows the two sets of seven supply names. */
        if (item == noItem) {
            GetIndString(label, supplyNames, 15);
            AppendString(label, text);
        } else if (item == cash) {
            AppendChar(text, '$');
            FormatMoney(amount, label);
            AppendString(label, text);
        } else if (amount == 1) {
            GetIndString(label, journalWords, 6);
            AppendString(label, text);
            GetIndString(label, supplyNames, item + 8);
            AppendString(label, text);
        } else {
            FormatAmount(amount, label);
            AppendString(label, text);
            GetIndString(label, journalWords, 7);
            AppendString(label, text);
            GetIndString(label, supplyNames, item + 1);
            AppendString(label, text);
        }
    }
}

/* Event 120 separates days in the journal. Mac Roman 0245 is a bullet. */
void JournalDate(Str255 text, char *entry)
{
    DateHeading *date;
    Str255 number, month;

    date = (DateHeading *)entry;
    CopyString(dateBullet, text);
    GetIndString(month, monthNames, date->month);
    AppendString(month, text);
    AppendChar(text, ' ');
    NumToString(date->day, number);
    AppendString(number, text);
    AppendString(dateComma, text);
    NumToString(date->year, number);
    AppendString(number, text);
    AppendString(dateEnd, text);
}

/* The upper three bits select a family member. Zero selects the leader,
   whose name lives outside the wagon record. */
void InsertMember(Str255 text, char detail)
{
    short slot, member;
    Str255 person, leader;

    slot = detail & slotMask;
    member = (detail >> 5) & 7;
    if (slot == localSlot) {
        if (member == 0) {
            LeaderName(person, localSlot);
            ReplaceString(leaderKey, text, person);
        } else
            ReplaceString(companionKey, text,
                    displayGame->records[displayGame->slots[localSlot]].names[member - 1]);
    } else {
        GetIndString(person, journalWords, 1);
        LeaderName(leader, slot);
        ReplaceString(wagonKey, person, leader);
        ReplaceString(personKey, text, person);
    }
}

/* Use "You" for the local player, lowercasing it inside a sentence. */
void InsertLeader(Str255 text, char detail, Boolean initial)
{
    Str255 name;

    if ((detail & slotMask) == localSlot) {
        GetIndString(name, journalWords, 2);
        if (!initial)
            name[1] = (name[1] >= 'A' && name[1] <= 'Z') ? name[1] + ('a' - 'A') : name[1];
        ReplaceString(localKey, text, name);
    } else {
        LeaderName(name, detail & slotMask);
        ReplaceString(otherKey, text, name);
    }
}

/* Save each line's first Pascal-string index. Use cumulative glyph
   positions for wrapping and end the fourth line with an ellipsis
   if there is no room for the rest. */
void WrapMessage(ItemHandle item, Message *message)
{
    short pos;
    short limit, width;
    short offsets[256];
    ItemStyle saved;

    if (message->text[0] == 0) {
        message->lineCount = 0;
        return;
    }
    UseItemStyle(item, &saved);
    TextFace(message->face);
    MeasureText(message->text[0], (Ptr)&message->text[1], (Ptr)offsets);
    UseItemStyle(0, &saved);
    width = (**item).bounds.right - (**item).bounds.left - 6;
    limit = width;
    message->lineCount = 0;
    message->lineStart[0] = 1;
    pos = 1;
    while (pos <= message->text[0] && message->lineCount < 4) {
        while (offsets[pos] < limit && pos <= message->text[0] && (char)message->text[pos] != '\n')
            ++pos;
        if (pos <= message->text[0]) {
            if ((char)message->text[pos] != '\n') {
                do {
                    --pos;
                } while ((char)message->text[pos] != ' ');
            }
            ++pos;
        }
        if (message->lineCount >= 3 && offsets[message->text[0]] >= limit) {
            pos = message->text[0];
            while (offsets[pos] > limit)
                --pos;
            pos -= 3;
            message->text[0] = pos;
            /* The ellipsis is Mac Roman. The original code indexes this
               final character with a signed byte. */
            message->text[(char)++message->text[0]] = '\311';
        }
        ++message->lineCount;
        message->lineStart[message->lineCount] = pos;
        limit = offsets[pos] + width - 15;
    }
}

/* A local note names its sole recipient or gives the recipient
   count. The public form has no recipient list. */
void JournalNote(Str255 text, WagonNote *note)
{
    short list;
    unsigned char *recipients;
    Str255 name;

    list = noteText;
    if (localSlot != (note->slot & slotMask))
        list += otherWagonNoteOffset;
    if (note->kind == privateNote) {
        recipients = (unsigned char *)note + noteTextOffset;
        recipients += recipients[0] + 1;
        if (recipients[0] == 1) {
            GetIndString(text, list, 3);
            if (localSlot == (note->slot & slotMask)) {
                LeaderName(name, recipients[1]);
                ReplaceString(recipientKey, text, name);
            }
        } else {
            GetIndString(text, list, 1);
            NumToString(recipients[0], name);
            ReplaceString(numberKey, text, name);
        }
    } else
        GetIndString(text, list, 2);
    if (list != noteText)
        InsertLeader(text, note->slot, true);
    ReplaceString(noteKey, text, note->text);
}

/* The journal counts teams of oxen, rounding up. Insert the
   conjunction before the last item in a multi-item list. */
void JournalSupplies(Str255 text, char *entry)
{
    short comma;
    SupplyNotice *notice;
    Str255 items, conjunction;

    notice = (SupplyNotice *)entry;
    items[0] = 0;
    if (notice->oxen > 0)
        AppendSupply(items, 0, (notice->oxen + 1) / 2);
    if (notice->clothes > 0)
        AppendSupply(items, 1, notice->clothes);
    if (notice->stock > 0)
        AppendSupply(items, 2, notice->stock);
    if (notice->wheels > 0)
        AppendSupply(items, 3, notice->wheels);
    if (notice->axles > 0)
        AppendSupply(items, 4, notice->axles);
    if (notice->tongues > 0)
        AppendSupply(items, 5, notice->tongues);
    if (notice->food > 0)
        AppendSupply(items, 6, notice->food);
    if (notice->cents > 0)
        AppendSupply(items, cash, notice->cents);
    comma = LastComma(items);
    if (comma > 0) {
        GetIndString(conjunction, journalWords, 5);
        InsertString(conjunction, items, comma);
    }
    if (localSlot != ((unsigned char)entry[1] & slotMask) ||
        (items[0] == 0 && (*entry == 63 || *entry == 66))) {
        GetIndString(text, alternateSupplyText, *entry - 62);
        InsertLeader(text, (unsigned char)entry[1], true);
    } else {
        GetIndString(text, supplyText, *entry - 62);
        ReplaceString(itemsKey, text, items);
    }
}

/* Select the wording for the two sides of a trade. A third wagon
   can see the parties to a completed trade without the amounts. */
void JournalTrade(Str255 text, char *entry)
{
    TradeNotice *trade;
    Str255 label = "";
    trade = (TradeNotice *)entry;
    if (trade->second == localSlot) {
        GetIndString(text, tradeText, *entry - 69);
        if (*entry >= 72)
            InsertLeader(text, trade->first, true);
    } else if (trade->first == localSlot) {
        GetIndString(text, alternateTradeText, *entry - 69);
        if (*entry >= 71)
            InsertLeader(text, trade->second, true);
    } else if (trade->kind == 72) {
        GetIndString(text, tradeText, 11);
        LeaderName(label, trade->first);
        ReplaceString(firstKey, text, label);
        LeaderName(label, trade->second);
        ReplaceString(secondKey, text, label);
        return;
    } else {
        GetIndString(text, alternateTradeText, *entry - 69);
        if (*entry >= 71)
            InsertLeader(text, trade->second, true);
    }
    AppendSupply(label, trade->items & 15, trade->requested);
    ReplaceString(requestedKey, text, label);
    if (*entry >= 72) {
        label[0] = 0;
        AppendSupply(label, (trade->items >> 4) & 15, trade->payment);
        ReplaceString(paymentKey, text, label);
    }
}

/* Expand a wagon's proposal. Rest has distinct templates for an
   unspecified length, one day and multiple days. */
void JournalProposal(Str255 text, char *entry)
{
    Str255 choice;
    Proposal *proposal;

    GetIndString(text, proposalText, *entry - 84);
    proposal = (Proposal *)entry;
    InsertLeader(text, (unsigned char)entry[1], true);
    if (*entry == 88) {
        if (proposal->choice == 0) {
            GetIndString(text, alternateProposalText, 5);
            InsertLeader(text, (unsigned char)entry[1], true);
        } else if (proposal->choice != 1) {
            NumToString(proposal->choice, choice);
            ReplaceString(daysKey, text, choice);
        } else {
            GetIndString(text, alternateProposalText, *entry - 84);
            InsertLeader(text, (unsigned char)entry[1], true);
        }
    } else if (*entry == 89) {
        GetIndString(choice, paceNames, proposal->choice + 1);
        Lowercase(choice);
        ReplaceString(paceKey, text, choice);
    } else if (*entry == 92) {
        GetIndString(choice, journalWords, 3);
        ReplaceString(groupKey, text, choice);
        LeaderName(choice, proposal->choice);
        ReplaceString(leaveKey, text, choice);
    } else if (*entry == 93) {
        if (!proposal->choice)
            GetIndString(choice, journalWords, 9);
        else
            GetIndString(choice, journalWords, 10);
        ReplaceString(ruleKey, text, choice);
    }
}

/* Format an entry for either the journal panel or export. The panel
   also needs the first line, line breaks and emphasis for each row. */
void FormatMessage(ItemHandle item, char *entry, short index,
                   short *line, Message *message)
{
    enum { firstStory = 0 };
    unsigned char *text;

    ResetMessage(message);
    text = message->text;
    if (*entry == newDay)
        JournalDate(text, entry);
    /* Convert the zero-based story code to a one-based STR# index. */
    else if (*entry >= firstStory && *entry <= 19)
        GetIndString(text, storyText, *entry - (firstStory - 1));
    else if (*entry >= 20 && *entry <= 62) {
        JournalEvent(text, entry);
        if (localSlot == ((unsigned char)entry[1] & slotMask)) {
            switch (*entry) {
            case 23: case 24: case 26: case 27: case 29:
            case 34: case 35: case 37: case 38: case 39:
            case 40: case 41: case 42: case 53: case 54:
            case 55: case 56: case 57: case 58: case 59:
                message->face = bold;
                break;
            }
        }
    } else if (*entry >= 63 && *entry <= 69) {
        JournalSupplies(text, entry);
        if (localSlot == ((unsigned char)entry[1] & slotMask)) {
            switch (*entry) {
            case 64: case 65: case 66:
                message->face = bold;
                break;
            }
        }
    } else if (*entry >= 70 && *entry <= 84) {
        JournalTrade(text, entry);
        if (*entry == 71)
            message->face = bold;
    } else if (*entry >= 85 && *entry <= 95) {
        JournalProposal(text, entry);
        if (*entry == 88)
            message->face = bold;
    } else if (*entry >= 105 && *entry <= 111)
        JournalDecision(text, entry);
    else if (*entry >= privateNote && *entry <= publicNote) {
        JournalNote(text, (WagonNote *)entry);
        if (localSlot != ((unsigned char)entry[1] & slotMask))
            message->face = bold;
    } else
        text[0] = 0;
    /* The original punctuation test includes the characters between
       Z and a and stops before lowercase z. */
    if (text[text[0]] >= 'A' && text[text[0]] < 'z')
        AppendChar(text, '.');
    message->entryIndex = index;
    message->firstLine = *line;
    message->data = entry;
    if (item)
        WrapMessage(item, message);
    *line += message->lineCount;
}

/* The first byte selects the result or the vote's opening phrase.
   For votes the next two bytes describe the decision and its value. */
void JournalDecision(Str255 text, char *entry)
{
    Decision *decision;
    Str255 value;

    decision = (Decision *)entry;
    /* Record types start at 105, while string list entries start at 1. */
    GetIndString(text, decisionText, *entry - 104);
    if (*entry == 105) {
        NumToString(decision->choice, value);
        ReplaceString(weightKey, text, value);
    } else if (*entry == 110) {
        if (displayGame->count == 1)
            GetIndString(value, journalWords, 2);
        else
            GetIndString(value, journalWords, 12);
        ReplaceString(trainKey, text, value);
        /* For a blocked wagon this byte holds its slot. */
        InsertLeader(text, decision->action, false);
        if (localSlot == ((unsigned char)entry[1] & slotMask))
            GetIndString(value, localWagonDelays, decision->choice);
        else
            GetIndString(value, otherWagonDelays, decision->choice);
        AppendString(value, text);
    } else if (*entry == 111) {
        if (decision->action == 1)
            GetIndString(text, decisionText, 25);
        else {
            GetIndString(text, decisionText, 24);
            NumToString(decision->action, value);
            ReplaceString(votedKey, text, value);
            NumToString(decision->choice + decision->action, value);
            ReplaceString(totalKey, text, value);
        }
    } else {
        switch (decision->action) {
        case 1:
            GetIndString(value, decisionText, 7);
            AppendString(value, text);
            break;
        case 2:
            GetIndString(value, decisionText, 8);
            AppendString(value, text);
            break;

        /* The destination choice is a zero-based landmark index. */
        case 66:
            if (decision->choice < 17) {
                GetIndString(value, decisionText, 9);
                AppendString(value, text);
            }
            GetIndString(value, landmarkNames, decision->choice + 1);
            AppendString(value, text);
            break;

        /* The crossing choice occupies the high three bits. */
        case 130:
            GetIndString(text, decisionText, 10);
            GetIndString(value, decisionText, ((decision->choice >> 5) & 7) + 11);
            ReplaceString(crossingKey, text, value);
            break;
        case 3:
            GetIndString(value, decisionText, 15);
            AppendString(value, text);
            break;
        case 4:
            if (decision->choice == 1) {
                GetIndString(value, decisionText, 16);
                AppendString(value, text);
            } else {
                GetIndString(value, decisionText, 17);
                AppendString(value, text);
                NumToString(decision->choice, value);
                ReplaceString(durationKey, text, value);
            }
            break;
        case 5:
            GetIndString(value, decisionText, 18);
            AppendString(value, text);
            GetIndString(value, paceNames, decision->choice + 1);
            Lowercase(value);
            ReplaceString(speedKey, text, value);
            break;
        case 6:
            GetIndString(value, decisionText, 20);
            AppendString(value, text);
            break;
        case 10:
            GetIndString(value, decisionText, 19);
            AppendString(value, text);
            break;
        case 7:
            GetIndString(value, decisionText, 21);
            AppendString(value, text);
            ReplaceString(captainKey, text, displayGame->leaderNames[decision->choice]);
            break;
        case 8:
            GetIndString(value, decisionText, 22);
            AppendString(value, text);
            if (decision->choice == 255)
                GetIndString(value, journalWords, 9);
            else
                GetIndString(value, journalWords, 10);
            ReplaceString(governmentKey, text, value);
            break;
        case 9:
            GetIndString(value, decisionText, 23);
            AppendString(value, text);
            InsertLeader(text, decision->choice, false);
            break;
        case 17:
            GetIndString(value, decisionText, 26);
            AppendString(value, text);
            break;
        }
    }
}

/* Most event records pack the wagon into the low five bits of
   detail and a member, item or count into the high three. Journey
   milestones instead use the whole byte for a slot or landmark. */
void JournalEvent(Str255 text, char *entry)
{
    short number, owner;
    Str255 value;

    text[0] = 0;
    /* Event 20 maps to the first entry in the message lists.
       Choose wording for the local wagon or another leader below. */
    if (*entry == 25 || *entry == 20)
        GetIndString(text, eventText, *entry - 19);
    else if ((*entry >= 21 && *entry <= 24) || *entry == 35) {
        if (localSlot == ((unsigned char)entry[1] & slotMask))
            GetIndString(text, eventText, *entry - 19);
        else {
            GetIndString(text, alternateEventText, *entry - 19);
            InsertLeader(text, (unsigned char)entry[1], true);
        }
    } else if ((*entry >= 26 && *entry <= 29) ||
               (*entry >= 36 && *entry <= 42) ||
               (*entry >= 52 && *entry <= 59)) {
        GetIndString(text, eventText, *entry - 19);
        if (*entry == 53) {
            /* Drowning reports count people instead of naming one. */
            number = ((unsigned char)entry[1] >> 5) & 7;
            NumToString(number, value);
            ReplaceString(lossCountKey, text, value);
            if (number > 1)
                CopyString(membersEnding, value);
            else
                CopyString(oneEnding, value);
            ReplaceString(pluralKey, text, value);
            if (localSlot == ((unsigned char)entry[1] & slotMask))
                CopyString(yourWagon, value);
            else {
                owner = (unsigned char)entry[1] & slotMask;
                LeaderName(value, owner);
                AppendString(possessiveEnding, value);
            }
            ReplaceString(ownerKey, text, value);
        } else
            InsertMember(text, (unsigned char)entry[1]);
    } else if (*entry >= 30 && *entry <= 34) {
        if (localSlot == ((unsigned char)entry[1] & slotMask))
            GetIndString(text, eventText, *entry - 19);
        else {
            GetIndString(text, alternateEventText, *entry - 19);
            InsertLeader(text, (unsigned char)entry[1], true);
        }
        /* The upper three bits name the part. Skip the seven plural
           entries to get its singular name. */
        GetIndString(value, supplyNames, (((unsigned char)entry[1] >> 5) & 7) + 8);
        ReplaceString(partKey, text, value);
    } else if (*entry == 43) {
        GetIndString(text, eventText, *entry - 19);
        GetIndString(value, rationNames, (((unsigned char)entry[1] >> 5) & 7) + 1);
        Lowercase(value);
        ReplaceString(rationKey, text, value);
    } else if (*entry == partyGone) {
        /* For a departing party the local wagon gets the alternate
           wording and the other wagons get the usual event text. */
        if (((unsigned char)entry[1] & slotMask) == localSlot)
            GetIndString(text, alternateEventText, *entry - 19);
        else {
            GetIndString(text, eventText, *entry - 19);
            InsertLeader(text, (unsigned char)entry[1], true);
        }
    } else if (*entry == 45) {
        if (displayGame->count == 1)
            GetIndString(text, eventText, 27);
        else
            GetIndString(text, eventText, *entry - 19);
        GetIndString(value, landmarkNames, (unsigned char)entry[1] + 1);
        ReplaceString(stopKey, text, value);
    } else if (*entry == 50) {
        if ((unsigned char)entry[1] == 255)
            GetIndString(text, alternateEventText, *entry - 19);
        else {
            GetIndString(text, eventText, *entry - 19);
            ReplaceString(resumeKey, text, displayGame->leaderNames[(unsigned char)entry[1]]);
        }
        NumToString(displayGame->count, value);
        ReplaceString(resumedCountKey, text, value);
    } else if (*entry == 60) {
        GetIndString(text, alternateEventText, *entry - 19);
    } else if (*entry == 61 || *entry == 62) {
        GetIndString(text, eventText, *entry - 19);
    } else if (*entry == 48) {
        if (displayGame->slotCount == 1)
            GetIndString(text, journalWords, 11);
        else if ((unsigned char)entry[1] == 255)
            GetIndString(text, alternateEventText, *entry - 19);
        else {
            GetIndString(text, eventText, *entry - 19);
            ReplaceString(startKey, text, displayGame->leaderNames[(unsigned char)entry[1]]);
        }
        NumToString(displayGame->slotCount, value);
        ReplaceString(startingCountKey, text, value);
    } else if (*entry == 47) {
        if (((unsigned char)entry[1] >> 5) & 7) {
            GetIndString(text, eventText, *entry - 19);
            NumToString((unsigned char)entry[1] & 31, value);
            ReplaceString(groupCountKey, text, value);
        } else {
            GetIndString(text, alternateEventText, *entry - 19);
            InsertLeader(text, (unsigned char)entry[1], true);
        }
    } else if (*entry == 49) {
        GetIndString(text, eventText, *entry - 19);
        InsertLeader(text, (unsigned char)entry[1], true);
    } else if (*entry == 51) {
        GetIndString(text, eventText, *entry - 19);
        ReplaceString(vanishedKey, text, displayGame->leaderNames[(unsigned char)entry[1]]);
    }
}

/* A day heading with no visible events can be deferred. If a
   visible entry arrives for that day, return the heading first
   and leave the entry for the caller's next pass. */
Boolean ReadEntry(ItemHandle item, Boolean indexed, char **entry,
                  short *index, short *line, Message *message)
{
    Boolean visible;

    visible = !SkipMessage(*entry);
    if (!indexed) {
        if (**entry == newDay || (pendingHeading && pendingIndex >= *index))
            pendingHeading = 0;
        else if (visible && pendingHeading) {
            FormatMessage(item, pendingHeading, pendingIndex, line, message);
            pendingHeading = 0;
            return true;
        }
    }
    if (visible) {
        if (item)
            FormatMessage(item, *entry, *index, line, message);
    } else if (**entry == newDay && !indexed) {
        pendingHeading = *entry;
        pendingIndex = *index;
    }
    ++*index;
    *entry = NextMsg(*entry);
    return visible;
}

/* Seek to the closest index at or before the requested line. */
void ReadRange(ItemHandle item, short first, short stop, Message *destination, short *count)
{
    short block;
    char *entry;
    short index, line;

    stop = stop < journalState.totalLines ? stop : journalState.totalLines;
    *count = 0;
    block = journalState.changes.indexCount - 1;
    while (block >= 0) {
        if (journalState.entryLines[block] <= first)
            break;
        --block;
    }
    entry = journalState.firstMessage + journalState.entryOffsets[block];
    index = block * 8;
    line = journalState.entryLines[block];
    while (line < stop) {
        if (ReadEntry(item, true, &entry, &index, &line, destination)) {
            ++*count;
            ++destination;
        }
    }
}

/* Continue from the last visible entry until the requested screen line
   or the end of the log. */
void ReadFollowing(ItemHandle item, short stop, Message *last, Message *destination, short *count)
{
    char *entry;
    short index, line;

    *count = 0;
    entry = NextMsg(last->data);
    index = last->entryIndex + 1;
    line = last->firstLine + last->lineCount;
    while (line < stop && entry < journalState.endMessages) {
        if (ReadEntry(item, false, &entry, &index, &line, destination)) {
            ++destination;
            ++*count;
        }
    }
}

/* Apply the journal style only long enough to measure line height.
   The scrollbar is the second child of the same parent. */
void InitJournalPanel(ItemHandle item)
{
    ItemStyle saved;
    ItemHandle bar;

    visibleCount = 0;
    pendingHeading = 0;
    UseItemStyle(item, &saved);
    GetFontInfo(&journalFont);
    UseItemStyle(0, &saved);
    lineHeight = journalFont.ascent + journalFont.descent + journalFont.leading;
    journalItem = item;
    bar = FindItem((**item).parent, 2);
    journalBar = (ControlHandle)(**bar).data;
    journalPage.lastPage = journalPage.firstLine = 0;
    firstQueue.next = firstQueue.start;
    secondQueue.next = secondQueue.start;
}

/* Draw only the exposed interval. Wrapped lines use a 12-pixel
   hanging indent and the positions computed by WrapMessage. */
void DrawJournal(ItemHandle item, short start, short stop)
{
    short part, line;
    Point pen;
    short i;
    ItemStyle saved;
    Message *message;

    if ((**item).suspendCount)
        return;

    UseItemStyle(item, &saved);
    pen.v = (**item).bounds.top + journalFont.leading + journalFont.ascent + 3;
    pen.h = (**item).bounds.left + 3;
    for (i = 0; i < visibleCount; ++i) {
        message = &visibleEntries[i];
        for (part = 0; part < message->lineCount; ++part) {
            line = message->firstLine + part;
            if (line < journalPage.firstLine)
                continue;
            if (line < start) {
                pen.v += lineHeight;
                continue;
            }
            if (line >= stop) {
                UseItemStyle(0, &saved);
                return;
            }
            MoveTo(pen.h + (part == 0 ? 0 : 12), pen.v);
            TextFace(message->face);
            DrawText(message->text, message->lineStart[part],
                     message->lineStart[part + 1] - message->lineStart[part]);
            pen.v += lineHeight;
        }
    }
    UseItemStyle(0, &saved);
}

/* Follow newly appended rows. Scroll the retained text and paint
   only the uncovered lines unless this is the first full page. */
void FollowJournal(ItemHandle item)
{
    short next, old, shift;
    Rect bounds;
    RgnHandle exposed;

    old = journalPage.firstLine;
    next = journalPage.lastPage;
    journalPage.firstLine = next;
    if ((**item).suspendCount != 0)
        return;
    if (next != GetCtlValue(journalBar))
        SetCtlValue(journalBar, next);
    shift = (old - next) * lineHeight;
    if (!shift) {
        DrawJournal(item, next, next + pageLines);
        return;
    }
    bounds = (**item).bounds;
    bounds.top += 3;
    bounds.bottom = (**item).bounds.bottom - 3;
    exposed = NewRgn();
    ScrollRect(&bounds, 0, shift, exposed);
    DisposeRgn(exposed);
    if (!old)
        DrawJournal(item, next, next + pageLines);
    else
        DrawJournal(item, old + pageLines > next ? old + pageLines : next, next + pageLines);
}

/* Discard the old index and any waiting packets on leaving the panel. */
void ClearJournal(void)
{
    journalState.endMessages = journalState.firstMessage;
    journalState.changes.indexCount = 0;
    journalState.changes.discardedBytes = 0;
    journalState.changes.discardedEntries = 0;
    journalState.changes.discardedLines = 0;
    journalState.changes.previousLine = 0;
    journalState.changes.messageCount = 0;
    journalState.totalLines = 0;
    journalState.lastDate = 0;
    firstQueue.next = firstQueue.start;
    secondQueue.next = secondQueue.start;
}

/* A queued packet carries a length and a four-byte date before the
   event. The saved journal keeps only the event, padded to a word. */
char *SaveEntry(char *packet)
{
    long length;
    short payload;

    payload = *(short *)packet - 4;
    packet += 6;
    length = NextMsg(packet) - packet;
    if (journalState.endMessages + length >= journalState.firstMessage + journalBytes)
        TrimJournal();
    if (length == 2)
        *(short *)journalState.endMessages = *(short *)packet;
    else if (length == 4)
        *(long *)journalState.endMessages = *(long *)packet;
    else
        BlockMove((Ptr)packet, (Ptr)journalState.endMessages, length);
    if ((journalState.changes.messageCount & 7) == 0) {
        journalState.entryOffsets[journalState.changes.indexCount] = journalState.endMessages - journalState.firstMessage;
        ++journalState.changes.indexCount;
    }
    journalState.endMessages += length;
    ++journalState.changes.messageCount;
    return packet + payload;
}

/* The first date fills the usual packet prefix. SaveEntry skips that
   prefix, so the date also goes in the heading itself. */
void AddHeading(long date)
{
    JournalHeading heading;

    heading.date = date;
    heading.length = 10;
    heading.kind = newDay;
    heading.detail = 0;
    heading.headingDate = date;
    SaveEntry((char *)&heading);
    journalState.lastDate = date;
}

/* Drain the packet queue in order, inserting a date heading only when
   the date advances. */
void ProcessJournal(JournalQueue *queue)
{
    long date;
    char *packet;

    if (queue->dropped > 0)
        queue->dropped = 0;
    packet = queue->start;
    while (packet < queue->next) {
        date = *(long *)(packet + 2);
        if (date > journalState.lastDate)
            AddHeading(date);
        packet = SaveEntry(packet);
    }
    queue->next = queue->start;
}

/* Save arrivals while the other queue is being read. Include any
   records received during that pass before updating the display. */
void UpdateJournal(ItemHandle item)
{
    short oldCount;
    char *oldEnd;

    if (firstQueue.start != firstQueue.next) {
        oldCount = journalState.changes.messageCount;
        oldEnd = journalState.endMessages;
        activeJournal = &secondQueue;
        ProcessJournal(&firstQueue);
        activeJournal = &firstQueue;
        if (secondQueue.start != secondQueue.next)
            ProcessJournal(&secondQueue);
        if (item)
            AppendEntries(item, journalState.changes.messageCount - (oldCount - journalState.changes.discardedEntries),
                          oldEnd - journalState.changes.discardedBytes);
    }
}

/* Journal events arrive with a 14-byte fragment header. Round the
   payload up to an even length and retain the length before the data. */
void ReceiveJournal(Ptr bytes)
{
    short length;
    Fragment *header = (Fragment *)bytes;

    if (displayGame->flags != 0) {
        if (!AcceptSender(header->source))
            return;
        length = header->length - sizeof(Fragment);
        if ((length & 1) != 0)
            ++length;
        if (activeJournal->next + length + 1 >= activeJournal->limit) {
            ++activeJournal->dropped;
            return;
        }
        *(short *)activeJournal->next = length;
        activeJournal->next += 2;
        if (length == 2)
            *(short *)activeJournal->next = *(short *)(bytes + sizeof(Fragment));
        else if (length == 4)
            *(long *)activeJournal->next = *(long *)(bytes + sizeof(Fragment));
        else
            BlockMove(bytes + sizeof(Fragment), (Ptr)activeJournal->next, length);
        activeJournal->next += length;
    }
}

/* Free about a quarter of the buffer at an eight-record boundary.
   Shift all byte offsets, line numbers and cached records together. */
void TrimJournal(void)
{
    short blocks, i, lines, bytes, records;
    long size;
    char *start;
    short *offset, *line;
    Message *message;

    blocks = journalState.changes.indexCount / 4;
    if (1 > blocks)
        blocks = 1;
    bytes = journalState.entryOffsets[blocks];
    lines = journalState.entryLines[blocks];
    records = blocks * 8;
    start = journalState.firstMessage + bytes;
    size = journalState.endMessages - start;
    BlockMove((Ptr)start, (Ptr)journalState.firstMessage, size);
    size = (Ptr)&journalState.entryLines[journalState.changes.indexCount] - (Ptr)&journalState.entryLines[blocks];
    BlockMove((Ptr)&journalState.entryLines[blocks], (Ptr)journalState.entryLines, size);
    BlockMove((Ptr)&journalState.entryOffsets[blocks], (Ptr)journalState.entryOffsets, size);
    /* Offsets and line numbers in the copied index still refer to
       the old start of the journal. Make the first survivor line zero. */
    offset = journalState.entryOffsets;
    line = journalState.entryLines;
    i = journalState.changes.indexCount - blocks;
    while (i--) {
        *line++ -= lines;
        *offset++ -= bytes;
    }
    for (i = 0; i < visibleCount; ++i) {
        message = &visibleEntries[i];
        message->entryIndex -= records;
        message->firstLine -= lines;
        message->data -= bytes;
    }
    /* A negative line now identifies a cached message that was discarded. */
    i = 0;
    while (visibleEntries[i].firstLine < 0 && i < visibleCount)
        ++i;
    if (i != 0) {
        size = (visibleCount - i) * sizeof(Message);
        BlockMove((Ptr)&visibleEntries[i], (Ptr)visibleEntries, size);
        visibleCount -= i;
    }
    journalState.endMessages -= bytes;
    journalState.changes.messageCount -= records;
    journalState.totalLines -= lines;
    journalState.changes.indexCount -= blocks;
    journalState.changes.discardedBytes += bytes;
    journalState.changes.discardedEntries += records;
    journalState.changes.discardedLines += lines;
    if (!journalState.changes.previousLine)
        journalState.changes.previousLine = journalPage.firstLine - lines;
    else
        journalState.changes.previousLine -= lines;
    journalPage.firstLine -= lines;
    journalPage.lastPage -= lines;
    if (!(**journalItem).suspendCount) {
        SetCtlMax(journalBar, journalPage.lastPage);
        SetCtlValue(journalBar, journalPage.firstLine);
    }
    /* The heading may still be waiting for its first message.
       Move its text pointer only if the heading survived. */
    if (pendingHeading) {
        pendingIndex -= lines;
        if (pendingIndex < 0)
            pendingHeading = 0;
        else
            pendingHeading -= bytes;
    }
}

/* Recreate the index after restoring a journal. Retain the old end
   offset when moving the pointers to the live buffers. */
void RebuildJournal(void)
{
    short bottom;
    char *entry;
    Message message;
    Rect bounds;
    GrafPtr saved;

    if (journalPanel) {
        InitJournalPanel(journalPanel);
        journalState.endMessages = journalData + (journalState.endMessages - journalState.firstMessage);
        journalState.firstMessage = journalData;
        journalState.entryOffsets = recordOffsets;
        journalState.entryLines = lineOffsets;
        entry = journalState.firstMessage;
        journalState.totalLines = 0;
        journalState.changes.indexCount = 0;
        journalState.changes.messageCount = 0;
        while (entry < journalState.endMessages) {
            if ((journalState.changes.messageCount & 7) == 0) {
                journalState.entryOffsets[journalState.changes.indexCount] = entry - journalState.firstMessage;
                journalState.entryLines[journalState.changes.indexCount] = journalState.totalLines;
                ++journalState.changes.indexCount;
            }
            ReadEntry(journalPanel, false, &entry, &journalState.changes.messageCount, &journalState.totalLines, &message);
        }
        /* Keep the panel bounds while drawing into the trail window. */
        bounds = (**journalItem).bounds;
        GetPort(&saved);
        SetPort(trailPort);
        bottom = journalState.totalLines - pageLines < 0 ? 0 : journalState.totalLines - pageLines;
        if (!(**journalItem).suspendCount)
            SetCtlMax(journalBar, bottom);
        journalPage.lastPage = bottom;
        ScrollJournal(journalItem, -1, bottom);
        SetPort(saved);
    }
}

/* A page button advances seven lines, leaving one line in common. */
unsigned long ScrollAction(ItemHandle item, ItemEvent *event)
{
    short next;
    ControlHandle control;

    if (event->kind == clickItem && event->detail.where.v == event->detail.where.h) {
        /* The game fetches the control here but uses only the part code. */
        control = (ControlHandle)(**item).data;
        switch (event->detail.where.h) {
        case inUpButton:
            next = journalPage.firstLine - 1;
            break;
        case inDownButton:
            next = journalPage.firstLine + 1;
            break;
        case inPageUp:
            next = journalPage.firstLine - 7;
            break;
        case inPageDown:
            next = journalPage.firstLine + 7;
            break;
        }
        if (next > journalPage.lastPage)
            next = journalPage.lastPage;
        if (next < 0)
            next = 0;
        ScrollJournal(journalItem, journalPage.firstLine, next);
        return true;
    }
    return false;
}

/* Connect the journal panel and its scroll bar when the dialog opens. */
unsigned long MessageAction(ItemHandle item, ItemEvent *event)
{
    short old;
    ItemHandle bar;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            return DIALOG_RESOURCE(6, 5500);
        SetItemSize(item, 1, 12);
        SetItemHandler(item, 1, JournalPanel, 0);
        bar = FindItem(item, 2);
        if (!(**item).suspendCount)
            ResumeIndexedItem(item, 2);
        (**bar).action = ScrollAction;
        break;
    case clickItem:
        if (event->detail.where.h == 2 && event->detail.where.v == 129) {
            old = journalPage.firstLine;
            journalPage.firstLine = GetCtlValue(journalBar);
            ScrollJournal(FindItem(item, 1), old, journalPage.firstLine);
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Reuse the overlapping part of the 18-record cache. A long jump
   seeks through the index. For a short jump read only the missing
   records above or below the cache. A negative old line requests
   a full redraw. */
void ScrollJournal(ItemHandle item, short old, short next)
{
    short first, stop, kept, excess, shift;
    Message incoming[cacheEntries];
    short count;
    Message *last;
    Rect bounds;
    RgnHandle exposed;

    scrollTick = TickCount();
    if (old == next)
        return;
    if (visibleCount != 0) {
        first = visibleEntries[0].firstLine;
        last = &visibleEntries[visibleCount - 1];
        stop = last->firstLine + last->lineCount;
    }
    if (!visibleCount || next + pageLines <= first || next + (pageLines - cacheEntries) >= stop) {
        visibleCount = 0;
        ReadRange(item, next, next + pageLines, visibleEntries, &visibleCount);
    } else if (next < first || next > stop - pageLines) {
        /* Scrolling back inserts records at the front. Scrolling forward
           appends them and may push the oldest records out of the cache. */
        if (next < first) {
            count = 0;
            ReadRange(item, next, first, incoming, &count);
            kept = cacheEntries <= count + visibleCount ? cacheEntries : count + visibleCount;
            BlockMove((Ptr)visibleEntries, (Ptr)&visibleEntries[count],
                      (kept - count) * sizeof(Message));
            BlockMove((Ptr)incoming, (Ptr)visibleEntries, count * sizeof(Message));
            visibleCount = kept;
        } else {
            ReadFollowing(item, next + pageLines, &visibleEntries[visibleCount - 1],
                          incoming, &count);
            if (cacheEntries < visibleCount + count) {
                excess = visibleCount + count - cacheEntries;
                visibleCount -= excess;
                BlockMove((Ptr)&visibleEntries[excess], (Ptr)visibleEntries,
                          visibleCount * sizeof(Message));
            }
            BlockMove((Ptr)incoming, (Ptr)&visibleEntries[visibleCount],
                      count * sizeof(Message));
            visibleCount += count;
        }
    }
    journalPage.firstLine = next;
    if ((**item).suspendCount != 0)
        return;
    if (next != GetCtlValue(journalBar))
        SetCtlValue(journalBar, next);
    bounds = (**item).bounds;
    if (old < 0) {
        EraseRect(&bounds);
        DrawJournal(item, next, next + pageLines);
        return;
    }
    /* ScrollRect moves pixels. Leave the three-pixel margins in place
       and draw only the journal lines newly exposed by the move. */
    shift = (old - next) * lineHeight;
    bounds.top += 3;
    bounds.bottom = (**item).bounds.bottom - 3;
    exposed = NewRgn();
    ScrollRect(&bounds, 0, shift, exposed);
    DisposeRgn(exposed);
    if (next > old)
        DrawJournal(item, old + pageLines > next ? old + pageLines : next, next + pageLines);
    else
        DrawJournal(item, next, old < next + pageLines ? old : next + pageLines);
}

/* Collect newly visible entries. Follow the bottom if it was already
   on screen, otherwise allow 900 ticks for reading older messages. */
void AppendEntries(ItemHandle item, short added, char *entry)
{
    long size;
    short count, keep, excess, oldBottom;
    Message *incoming;
    Message *source, *target;
    short index;

    incoming = (Message *)NewPtr((cacheEntries + 1) * sizeof(Message));
    count = 0;
    index = journalState.changes.messageCount - added;
    while (entry < journalState.endMessages) {
        /* Read into one extra slot. A hidden record can then be skipped
           without displacing the oldest visible entry. */
        if (count == cacheEntries + 1) {
            BlockMove((Ptr)&incoming[1], (Ptr)incoming, cacheEntries * sizeof(Message));
            --count;
        }
        /* The index counts every eighth record, even if ReadEntry
           produces no visible text for it. */
        if ((index & 7) == 0)
            journalState.entryLines[index / 8] = journalState.totalLines;
        if (ReadEntry(item, false, &entry, &index, &journalState.totalLines, &incoming[count]))
            ++count;
    }
    oldBottom = journalPage.lastPage;
    journalPage.lastPage = journalState.totalLines - pageLines > 0 ? journalState.totalLines - pageLines : 0;
    if (!(**item).suspendCount)
        SetCtlMax(journalBar, journalPage.lastPage);
    if (count > 0 && journalPage.firstLine == oldBottom) {
        keep = cacheEntries < count ? cacheEntries : count;
        excess = visibleCount + keep - cacheEntries;
        if (excess > 0) {
            source = &visibleEntries[excess];
            target = visibleEntries;
            size = (visibleCount - excess) * sizeof(Message);
            BlockMove((Ptr)source, (Ptr)target, size);
            visibleCount -= excess;
        }
        target = &visibleEntries[visibleCount];
        source = count <= cacheEntries ? incoming : &incoming[1];
        size = keep * sizeof(Message);
        BlockMove((Ptr)source, (Ptr)target, size);
        visibleCount += keep;
        FollowJournal(item);
    } else if (journalState.changes.discardedLines != 0 && journalState.changes.discardedLines > journalState.changes.previousLine) {
        ScrollJournal(item, journalState.changes.previousLine, journalPage.lastPage);
    } else if (count > 0) {
        /* Stay on an older page for 15 seconds after the last scroll. */
        if (scrollTick + 900 < TickCount())
            ScrollJournal(item, journalPage.firstLine, journalPage.lastPage);
    }
    journalState.changes.discardedBytes = 0;
    journalState.changes.discardedEntries = 0;
    journalState.changes.discardedLines = 0;
    journalState.changes.previousLine = 0;
    DisposPtr((Ptr)incoming);
}

/* Journal events use kind zero. A new party posts its opening
   inventory on the first timer tick. On closing export the text
   after processing the last arrivals. */
unsigned long JournalPanel(ItemHandle item, ItemEvent *event)
{
    DatedEvent resumed;
    DatedSupplies opening;
    Record *party;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            journalPanel = item;
            if (journalState.firstMessage == journalState.endMessages) {
                InitJournalPanel(item);
                openedJournal = 1;
            } else
                RebuildJournal();

            /* Install the journal receiver before announcing a resumed trip
               so the notice can be added to the restored history. */
            PktAddFilter(0, ReceiveJournal);
            if (resumedJournal) {
                resumedJournal = 0;
                resumed.year = game->year;
                resumed.month = game->month;
                resumed.day = game->day;
                resumed.detail = game->captain;
                if (documentType == 'WWDC')
                    resumed.event = 62;
                else
                    resumed.event = 60;
                SendMessage(0, broadcast, &resumed, sizeof(resumed), true);
            }
            StartTimer(item, 15);
        } else
            openedJournal = 0;
        break;
    case tickItem:
        UpdateJournal(item);
        /* Only a new journal needs a starting inventory. Send it once
           on the first timer update, then keep appending changes. */
        if (openedJournal) {
            party = &displayGame->records[displayGame->slots[localSlot]];
            opening.year = displayGame->year;
            opening.month = displayGame->month;
            opening.day = displayGame->day;
            opening.supplies.kind = 68;
            opening.supplies.slot = localSlot;
            opening.supplies.oxen = party->supplies[0];
            opening.supplies.clothes = party->supplies[1];
            opening.supplies.stock = party->supplies[2];
            opening.supplies.wheels = party->supplies[3];
            opening.supplies.axles = party->supplies[4];
            opening.supplies.tongues = party->supplies[5];
            opening.supplies.food = party->supplies[6];
            opening.supplies.cents = party->cents;
            SendMessage(0, broadcast, &opening, sizeof(opening), true);
            openedJournal = 0;
        }
        break;
    case clickItem:
        return 0;
    case keyItem:
        return 0;
    case drawItem:
        if (journalPage.lastPage != GetCtlMax(journalBar))
            SetCtlMax(journalBar, journalPage.lastPage);
        if (journalPage.firstLine != GetCtlValue(journalBar))
            SetCtlValue(journalBar, journalPage.firstLine);
        DrawJournal(item, journalPage.firstLine, journalPage.firstLine + pageLines);
        break;
    case closeItem:
        RemoveHandler(0);
        StopTimer(item);
        UpdateJournal(0);
        /* If the local slot is already empty, recover its saved wagon
           record before formatting the final export. */
        if (displayGame->slots[localSlot] == 255) {
            displayGame->slots[localSlot] = savedGame->slots[localSlot];
            displayGame->records[displayGame->slots[localSlot]] =
                savedGame->records[savedGame->slots[localSlot]];
        }
        if (modelText)
            ExportMessages(modelText);
        UnloadSeg((Ptr)ExportMessages);
        ClearJournal();
        journalPanel = 0;
        break;
    default:
        return 0;
    }
    return 1;
}
