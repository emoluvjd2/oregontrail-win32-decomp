/* End of the trail. Score the local wagon before showing the group
   average, then offer to save any score that qualifies. */
#include <Dialogs.h>
#include <Menus.h>
#include <TextEdit.h>
#include <ToolUtils.h>
#include "items.h"
#include "wagon.h"

#pragma segment Ending

enum { occupationMerchant = 5, occupationSaddlemaker, occupationTeacher };
enum { fileMenu = 1001, saveGame = 2, exportLog = 4, exitGame = 6 };
enum { okButton = 1, continueButton = 2, nameField = 3, vacant = 255 };
enum { scoreStyle = 0x010d, finalStyle = 0x030d };
enum { scoreText = 3004, occupationNames = 3005, healthNames = 3007, monthNames = 3014 };
enum { arrival = 9090, finalPicture = 9150, colorArrival = 19090, colorFinalPicture = 19150 };
enum { recordIndividual = 9100, otherCaptain = 9110, recordTrain = 9120,
       showIndividual = 9130, showTrain = 9140 };
enum { wagonPoints = 50, yokePoints = 4, roundsPerPoint = 50,
       poundsPerPoint = 25, centsPerPoint = 500, singularOffset = 7 };

short deathNotice, displayDepth = 1;
short limitEditWidth, editWidth;
unsigned char localSlot;
TEHandle modelText;
Model *displayGame, *savedGame;
ItemStyle welcomeStyle = {6322, bold, srcOr, 14, 0};

pascal void CopyString(Str255 source, Str255 destination);
pascal void AppendString(Str255 suffix, Str255 text);
pascal Boolean ReplaceString(Str255 key, Str255 text, Str255 value);
pascal void NumToString(long number, Str255 text);
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void EndSession(void);
void AppendJournal(TEHandle edit, Str255 text, Boolean newLine);
void AppendResourceText(short list, short index, TEHandle edit, Boolean newLine);
void LeaderName(Str255 text, unsigned char slot);
void FormatAmount(long value, Str255 text);
short UseItemStyle(ItemHandle item, ItemStyle *style);
void SetItemText(ItemHandle item, short index, Str255 text);
void ItemText(ItemHandle item, short index, Str255 text);
unsigned long PatternItem(ItemHandle, ItemEvent *);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
unsigned long RaftLanding(ItemHandle, ItemEvent *);

void DrawRightAligned(Str255 text, short right, short baseline)
{
    right -= StringWidth(text);
    MoveTo(right, baseline);
    DrawString(text);
}

enum { divisionSign = -42 }; /* Signed MacRoman character 0xd6 */

/* STR# 3005 lists the occupations in the table order. Store twice
   the bonus so that half points can be rounded up using integers. */
short occupationBonus[8] = {2, 4, 4, 2, 6, 3, 5, 7};
long endingScore;
short firstLeader;

void ReadScores(short train);
short QualifyingRank(long score);
short InsertScore(long score, Str255 text);
void OpenScoreFile(short train);
void SaveScores(void);
unsigned long IndividualScorePanel(ItemHandle, ItemEvent *);
unsigned long TrainScorePanel(ItemHandle, ItemEvent *);
unsigned long DrawIndividualScore(ItemHandle, ItemEvent *);
long WagonScore(short slot);

/* When all travelers have died, show the final picture and
   start the timer. Both dismissal and cleanup end the session. */
unsigned long FinalAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        deathNotice = 0;
        if (!(**item).data) {
            DisableItem(GetMHandle(fileMenu), exitGame);
            DisableItem(GetMHandle(fileMenu), saveGame);
        } else {
            SetItemHandler(item, 4, PatternItem, (unsigned long)&qd.black);
            SetItemHandler(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, finalPicture, colorFinalPicture, 0, displayDepth, false);
            StartTimer(item, 60);
        }
        return DIALOG_RESOURCE(finalStyle, finalPicture);
    case clickItem:
        CloseAction(FinalAction);
        EndSession();
        break;
    case closeItem:
        deathNotice = 0;
        EndSession();
        StopTimer(item);
        break;
    case tickItem:
        break;
    }
    return 1;
}

/* The arrival splash replaces the landing dialog. Continue opens
   the first score panel. */
unsigned long EndingAction(ItemHandle item, ItemEvent *event)
{
    MenuHandle menu;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            CloseAction(RaftLanding);
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, arrival, colorArrival, 0, displayDepth, false);
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 0);
            AppendResourceText(scoreText, 25, modelText, true);
        } else {
            menu = GetMHandle(fileMenu);
            DisableItem(menu, exitGame);
            DisableItem(menu, saveGame);
            EnableItem(menu, exportLog);
        }
        return DIALOG_RESOURCE(scoreStyle, arrival);
    case clickItem:
        if (event->detail.where.h == continueButton) {
            displayGame->flags = 0;
            QueueAction(IndividualScorePanel);
        }
        break;
    case closeItem:
        ClearDialogKeys();
        break;
    }
    return 1;
}

/* Sum the starting slots. The score panels divide this total by
   slotCount, including wagons that dropped out along the trail. */
long TrainScore(void)
{
    long total = 0;
    short slot;

    for (slot = 0; slot < displayGame->slotCount; ++slot)
        total += WagonScore(slot);
    return total;
}

/* A vacant slot scores zero. Each 35-point step in groupHealth
   costs 100 points per survivor. An odd ox counts as a full yoke,
   while food, ammunition and cash earn points only in whole lots. */
long WagonScore(short slot)
{
    long total = 0;
    Record *party;

    if (displayGame->slots[slot] == vacant)
        total = 0;
    else {
        party = &displayGame->records[displayGame->slots[slot]];
        total = party->living * (500 - party->groupHealth / 35 * 100);
        total += (party->supplies[oxen] + 1) / 2 * yokePoints;
        total += party->supplies[clothes] * 2;
        total += party->supplies[ammunition] / roundsPerPoint;
        total += party->supplies[wheels] * 2;
        total += party->supplies[axles] * 2;
        total += party->supplies[tongues] * 2;
        total += party->supplies[food] / poundsPerPoint;
        total += party->cents / centsPerPoint;
        total += wagonPoints;
        total = (total * occupationBonus[party->occupation] + 1) / 2;
    }
    return total;
}

/* STR# 3004 uses one substitution for health and one for each
   point value. Each occurrence below owns a distinct Pascal string. */
unsigned char healthKey[4] = "\p^0";
unsigned char survivorPointsKey[4] = "\p^1";
unsigned char oneWagon[4] = "\p1";
unsigned char wagonPointsKey[4] = "\p^1";
unsigned char oxenPointsKey[4] = "\p^1";
unsigned char partPointsKey[4] = "\p^1";
unsigned char clothingPointsKey[4] = "\p^1";
unsigned char bulletPointsKey[4] = "\p^1";
unsigned char foodPointsKey[4] = "\p^1";
unsigned char moneyPointsKey[4] = "\p^1";
unsigned char halfBonus[4] = "\p.5";
unsigned char healthNoteKey[4] = "\p^0";

/* The display tallies the same points as WagonScore, one line at
   a time, with separate singular labels seven positions later. */
unsigned long DrawIndividualScore(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 health, caption, score, text, label;
    Record *party;
    short spacing, right;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short digit;
    long points;
    short left, y, parts, i;

    if (event->kind == drawItem) {
        party = &displayGame->records[savedGame->slots[localSlot]];
        GetPenState(&pen);
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        y = (**item).bounds.top + font.leading + font.ascent;
        digit = CharWidth('0');

        /* Each step down the health scale costs 100 points per survivor.
           The same band selects the description printed to the left. */
        points = party->living * (500 - party->groupHealth / 35 * 100);
        total = points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->living, text);
        GetIndString(label, scoreText, 11 + (party->living == 1 ? singularOffset : 0));
        AppendString(label, text);
        GetIndString(health, healthNames, party->groupHealth / 35 + 1);
        for (i = 1; i <= health[0]; ++i)
            health[i] = (health[i] >= 'A' && health[i] <= 'Z')
                ? health[i] + ('a' - 'A') : health[i];
        ReplaceString(healthKey, text, health);
        FormatAmount(500 - party->groupHealth / 35 * 100, label);
        ReplaceString(survivorPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = wagonPoints;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        CopyString(oneWagon, text);
        GetIndString(label, scoreText, 5);
        AppendString(label, text);
        FormatAmount(wagonPoints, label);
        ReplaceString(wagonPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* Give four points per yoke, rounding an odd team up to a pair. */
        points = (party->supplies[oxen] + 1) / 2 * yokePoints;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount((party->supplies[oxen] + 1) / 2, text);
        GetIndString(label, scoreText, 12 + ((party->supplies[oxen] + 1) / 2 == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(yokePoints, label);
        ReplaceString(oxenPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        parts = party->supplies[wheels] + party->supplies[axles] + party->supplies[tongues];
        points = parts * 2;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(parts, text);
        GetIndString(label, scoreText, 13 + (parts == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(2, label);
        ReplaceString(partPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = party->supplies[clothes] * 2;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[clothes], text);
        GetIndString(label, scoreText, 14 + (party->supplies[clothes] == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(2, label);
        ReplaceString(clothingPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* Award one point per 50 rounds or 25 pounds of food. */
        points = party->supplies[ammunition] / roundsPerPoint;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[ammunition], text);
        GetIndString(label, scoreText, 15 + (party->supplies[ammunition] == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(roundsPerPoint, label);
        ReplaceString(bulletPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = party->supplies[food] / poundsPerPoint;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[food], text);
        GetIndString(label, scoreText, 16 + (party->supplies[food] == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(poundsPerPoint, label);
        ReplaceString(foodPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* The singular check tests cents, even though the row shows dollars. */
        points = party->cents / centsPerPoint;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->cents / 100, text);
        GetIndString(label, scoreText, 17 + (party->cents == 1 ? singularOffset : 0));
        AppendString(label, text);
        FormatAmount(5, label);
        ReplaceString(moneyPointsKey, text, label);
        DrawRightAligned(text, left, y);

        PenSize(1, 1);
        MoveTo(left + digit, y);
        DrawChar('+');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        y += spacing + 2;

        /* The last three occupations have a half-unit bonus. */
        FormatAmount(occupationBonus[party->occupation] / 2, text);
        if (party->occupation == occupationMerchant ||
            party->occupation == occupationSaddlemaker ||
            party->occupation == occupationTeacher)
            AppendString(halfBonus, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, occupationNames, party->occupation + 1);
        GetIndString(label, scoreText, 6);
        AppendString(label, text);
        DrawRightAligned(text, left, y);
        MoveTo(left + digit, y);
        DrawChar('x');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);

        /* Occupation factors are stored doubled. Adding one before
           dividing rounds a half point up in the final score. */
        total = (total * occupationBonus[party->occupation] + 1) / 2;
        y += spacing + 2;
        GetIndString(caption, scoreText, 4);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, score);
        DrawRightAligned(score, right, y);
        FormatAmount(party->living, text);
        GetIndString(label, scoreText, 26 + (party->living == 1 ? 0 : 1));
        AppendString(label, text);
        ReplaceString(healthNoteKey, text, health);
        AppendJournal(modelText, text, true);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, score, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* With eight wagons or fewer there is room to show a row per leader.
   Separate the local wagon by drawing its name with the outline face. */
unsigned long DrawTrainScore(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 text, caption, suffix;
    short spacing, left, right;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short digit;
    long points;
    short height;
    short face;
    short y, slot;

    if (event->kind == drawItem) {
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        height = (**item).bounds.bottom - (**item).bounds.top;
        y = (**item).bounds.top + font.leading + font.ascent
          + (height - spacing * (displayGame->count + 3) + 4) / 2;
        GetPenState(&pen);
        digit = CharWidth('0');
        GetIndString(suffix, scoreText, 7);
        total = 0;
        /* A vacant slot has no leader or points, so it gets no row. */
        for (slot = 0; slot < displayGame->slotCount; ++slot) {
            if (displayGame->slots[slot] != vacant) {
                if (slot == localSlot) {
                    face = qd.thePort->txFace;
                    TextFace(face | outline);
                }
                points = WagonScore(slot);
                total += points;
                FormatAmount(points, text);
                DrawRightAligned(text, right, y);
                LeaderName(text, slot);
                AppendString(suffix, text);
                DrawRightAligned(text, left, y);
                if (slot == localSlot)
                    TextFace(face);
                y += spacing;
            }
        }
        y -= spacing;
        PenSize(1, 1);
        MoveTo(left + digit, y);
        DrawChar('+');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        y += spacing;
        /* The divisor still includes vacant slots. Use the same number
           in the displayed arithmetic and the journal average. */
        FormatAmount(displayGame->slotCount, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, scoreText, 8);
        DrawRightAligned(text, left, y);
        MoveTo(left + digit, y);
        DrawChar(divisionSign);
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        total /= displayGame->slotCount;
        GetIndString(caption, scoreText, 9);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, text, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* Larger trains show only the sum, number of starting wagons and
   average. Empty slots remain in the divisor in both versions. */
unsigned long DrawTrainSummary(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 text, caption;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short height, digit;
    short spacing, right, left, y;

    if (event->kind == drawItem) {
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        height = (**item).bounds.bottom - (**item).bounds.top;
        y = (**item).bounds.top + font.leading + font.ascent
          + (height - 3 * spacing + 2) / 2;
        GetPenState(&pen);
        digit = CharWidth('0');
        total = TrainScore();
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, scoreText, 10);
        DrawRightAligned(text, left, y);
        y += spacing;
        FormatAmount(displayGame->slotCount, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, scoreText, 8);
        DrawRightAligned(text, left, y);
        /* Lay out the score as long division. The rule goes below
           the wagon count, with one digit of clearance for the sign. */
        MoveTo(left + digit, y);
        DrawChar(divisionSign);
        PenSize(1, 1);
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        total /= displayGame->slotCount;
        y += spacing + 2;
        GetIndString(caption, scoreText, 9);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, text, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* A qualifying score can be named by the captain or a lone wagon.
   With no captain, the first occupied slot takes that role. Zero
   marks another player's qualifying score and -1 a nonqualifying one. */
unsigned long TrainScorePanel(ItemHandle panel, ItemEvent *event)
{
    Str255 suffix, name;
    /* Reuse the default name buffer when the user confirms the edit. */
    unsigned char *entry = name;
    ItemHandle item = panel;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            if (displayGame->count <= 8)
                SetItemHandler(item, 2, DrawTrainScore, 0);
            else
                SetItemHandler(item, 2, DrawTrainSummary, 0);
            if (endingScore == 0 || (endingScore > 0 && savedGame->captain != vacant)) {
                if (savedGame->captain != vacant)
                    LeaderName(name, savedGame->captain);
                else
                    LeaderName(name, firstLeader);
                if (endingScore == 0)
                    GetIndString(suffix, 3000, 21);
                else
                    GetIndString(suffix, 3000, 20);
                AppendString(suffix, name);
                SetItemText(item, nameField, name);
            }
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 1);
            limitEditWidth = 1;
            editWidth = 240;
        } else {
            (**item).attributes = welcomeStyle;
            ReadScores(1);
            endingScore = TrainScore() / displayGame->slotCount;
            if (QualifyingRank(endingScore) >= 0) {
                for (firstLeader = 0; firstLeader < displayGame->slotCount; ++firstLeader)
                    if (displayGame->slots[firstLeader] != vacant)
                        break;
                if (displayGame->count == 1 || savedGame->captain == localSlot ||
                    (savedGame->captain == vacant && localSlot == firstLeader))
                    return DIALOG_RESOURCE(scoreStyle, recordTrain);
                endingScore = 0;
                return DIALOG_RESOURCE(scoreStyle, otherCaptain);
            }
            endingScore = -1;
            return DIALOG_RESOURCE(scoreStyle, showTrain);
        }
    case clickItem:
        switch (event->detail.where.h) {
        case okButton:
            ClearDialogKeys();
            if (endingScore > 0) {
                ItemText(item, nameField, entry);
                if (entry[0] == 0)
                    GetIndString(entry, 3000, 19);
                OpenScoreFile(1);
                InsertScore(endingScore, entry);
                SaveScores();
            }
            limitEditWidth = 0;
            EndSession();
            break;
        }
        break;
    }
    return 1;
}

/* Format the arrival date with the month resource, and offer to
   record the local wagon before proceeding to the train score. */
unsigned long IndividualScorePanel(ItemHandle item, ItemEvent *event)
{
    Str255 name, date, number;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemHandler(item, 2, DrawIndividualScore, 0);
            if (endingScore > 0)
                SetItemText(item, nameField, savedGame->leaderNames[localSlot]);
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 1);
            limitEditWidth = 1;
            editWidth = 240;
        } else {
            (**item).attributes = welcomeStyle;
            ReadScores(0);
            endingScore = WagonScore(localSlot);
            GetIndString(date, monthNames, savedGame->month);
            date[++date[0]] = ' ';
            NumToString(savedGame->day, number);
            AppendString(number, date);
            date[++date[0]] = ',';
            date[++date[0]] = ' ';
            NumToString(savedGame->year, number);
            AppendString(number, date);
            ParamText(date, 0, 0, 0);
            /* Only the qualifying dialog has a name to save. Clear the score
               for the other dialog so its OK button skips the file update. */
            if (QualifyingRank(endingScore) >= 0)
                return DIALOG_RESOURCE(scoreStyle, recordIndividual);
            endingScore = 0;
            return DIALOG_RESOURCE(scoreStyle, showIndividual);
        }
    case clickItem:
        switch (event->detail.where.h) {
        case okButton:
            ClearDialogKeys();
            if (endingScore > 0) {
                ItemText(item, nameField, name);
                if (name[0] == 0)
                    GetIndString(name, 3000, 18);
                OpenScoreFile(0);
                InsertScore(endingScore, name);
                SaveScores();
            }
            limitEditWidth = 0;
            if (displayGame->slotCount > 1)
                QueueAction(TrainScorePanel);
            else
                EndSession();
            break;
        }
        break;
    }
    return 1;
}
