// Describe supply losses and deaths in the dialog and journal.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"


#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"
const int firstpersonsingular = 1;
const int firstpersonplural = 2;
const int numvoices = 3;

// Each @ code selects a string for the variable argument list.
// The formatter supplies at most six arguments on each pass.

const int maxreplaceablestrings = 6;

// Both the dialog and journal keep pointers to text in this object.
// The formatted list follows the active message in the data segment.
CUserMessage usermessage;
static signed char supplylist[320];

// Every item count and every party slot starts at zero.
CSupplyList::CSupplyList()
{
    short i;
    for (i = 0; i < people + peoplemax; ++i)
        sl[i] = 0;
}

// In the Win16 module the list formatter and test precede wagon changes.
// Event details
//
// The first eight positions can contain quantities. The remaining
// five correspond to party members, including the leader. A flag in
// one of those slots means to print a name instead of a quantity.
//
// The caller has already applied any loss to the wagon and removed
// earlier deaths. Here we only format what remains in the list.

// Build the supply and casualty lines for the
// current event. Each nonzero goods slot selects a singular or plural name.
// Party slots append the caller's note to the traveler's name. Return the
// line count so the event dialog can reserve enough space.
int CSupplyList::FillInSupplies(signed char *note)
{
    short i;
    short plural;
    short copied;
    char tempstring[40];
    char *s = supplylist;  // First free character.
    short lines = 0;

    *s = '\0';
    for (i = 0; i < people; ++i) {
        if (sl[i]) {
            plural = sl[i] > 1 ? 1 : 0;
            LoadString(Main::hInstance, i * 2 + plural + 900, tempstring, 39);
            copied = wsprintf(s, "     %d %s\n", sl[i], tempstring);
            s += copied;
            ++lines;
        }
    }
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i]) {
            copied = wsprintf(s, "     %s %s\n", usergame->GetName(i - people), note);
            s += copied;
            ++lines;
        }
    }
    if (lines)
        *--s = '\0';  // Drop the final newline.
    usermessage.SetSupply(supplylist);
    return lines;
}

// Test the list after applying it to the wagon.
//
// A risk roll can succeed without removing any supplies. The random
// quantity can be zero, or the party might already have run out.
// A death in an earlier event can also leave a marked slot empty.
//
// DoFord uses the result to distinguish a tip from a tip with losses.
// A damaged ferry likewise has separate messages for the two cases.
//
// Include all travelers in the test. The party can lose someone
// without losing any cargo.
// A supply list can include goods and individual party members.
int CSupplyList::SomethingThere()
{
    short i;
    int there = 0;
    for (i = 0; i < people + peoplemax; ++i) {
        if (sl[i])
            there = 1;
    }
    return there;
}

// Load the wagon
//
// Each kind of supply has its own capacity. Reduce the incoming
// quantity to the available space before updating any inventory.
// The list itself then holds the quantities accepted by the wagon.
//
// Trade checks the same limits in CantCarry before it offers a deal.
// There the player either gets the entire quantity or no offer.
//
// Food includes the perishable reserve when calculating free space.
// Newly acquired food goes into the ordinary stock.
//
// The cash entry has no upper limit here.
// The list holds whole dollars. Convert them to cents before
// adding them to the saved balance.
void CSupplyList::AddToWagon()
{
    short maxnew;
    maxnew = (short)(oxenmax - usergame->GetOxen());
    if (sl[ox] > maxnew) {
        sl[ox] = maxnew;
    }
    maxnew = (short)(clothesmax - usergame->GetClothing());
    if (sl[clothes] > maxnew) {
        sl[clothes] = maxnew;
    }
    maxnew = (short)(bulletsmax - usergame->GetBullets());
    if (sl[bullet] > maxnew) {
        sl[bullet] = maxnew;
    }
    maxnew = (short)(wheelmax - usergame->GetWheels());
    if (sl[wheel] > maxnew) {
        sl[wheel] = maxnew;
    }
    maxnew = (short)(axlemax - usergame->GetAxles());
    if (sl[axle] > maxnew) {
        sl[axle] = maxnew;
    }
    maxnew = (short)(tonguemax - usergame->GetTongues());
    if (sl[tongue] > maxnew) {
        sl[tongue] = maxnew;
    }
    maxnew = (short)(foodmax - usergame->GetTotalFood());
    if (sl[food] > maxnew) {
        sl[food] = maxnew;
    }
    usergame->SetOxen(usergame->GetOxen() + sl[ox]);
    usergame->SetClothing(usergame->GetClothing() + sl[clothes]);
    usergame->SetBullets(usergame->GetBullets() + sl[bullet]);
    usergame->SetWheels(usergame->GetWheels() + sl[wheel]);
    usergame->SetAxles(usergame->GetAxles() + sl[axle]);
    usergame->SetTongues(usergame->GetTongues() + sl[tongue]);
    usergame->SetFood(usergame->GetFood() + sl[food]);
    usergame->SetMoney(usergame->GetMoney() + sl[dollar] * long(dollarcost));
}

// USERMSG.CPP. Apply supply losses and report newly deceased travelers.
void CSupplyList::TakeFromWagon()
{
    short i;

    // Trim each loss to the current contents of the wagon.
    // Keep those quantities in the list for the event message.
    if (sl[ox] > usergame->GetOxen()) {
        sl[ox] = usergame->GetOxen();
    }
    if (sl[clothes] > usergame->GetClothing()) {
        sl[clothes] = usergame->GetClothing();
    }
    if (sl[bullet] > usergame->GetBullets()) {
        sl[bullet] = usergame->GetBullets();
    }
    if (sl[wheel] > usergame->GetWheels()) {
        sl[wheel] = usergame->GetWheels();
    }
    if (sl[axle] > usergame->GetAxles()) {
        sl[axle] = usergame->GetAxles();
    }
    if (sl[tongue] > usergame->GetTongues()) {
        sl[tongue] = usergame->GetTongues();
    }
    if (sl[food] > usergame->GetTotalFood()) {
        sl[food] = usergame->GetTotalFood();
    }

    // Apply the losses after the amounts have been checked.
    usergame->SetOxen(usergame->GetOxen() - sl[ox]);
    usergame->SetClothing(usergame->GetClothing() - sl[clothes]);
    usergame->SetBullets(usergame->GetBullets() - sl[bullet]);
    usergame->SetWheels(usergame->GetWheels() - sl[wheel]);
    usergame->SetAxles(usergame->GetAxles() - sl[axle]);
    usergame->SetTongues(usergame->GetTongues() - sl[tongue]);

    // Consume perishable food first. Only the remainder comes from Food.
    if (usergame->GetPerishableFood() < sl[food]) {
        sl[food] -= usergame->GetPerishableFood();
        usergame->SetPerishableFood(0);
        usergame->SetFood(usergame->GetFood() - sl[food]);
    } else {
        usergame->SetPerishableFood(usergame->GetPerishableFood() - sl[food]);
    }
    usergame->SetMoney(usergame->GetMoney() - 100L * sl[dollar]);

    // Clear earlier deaths from the report before recording the new ones.
    // Party slots follow the eight quantities.
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i] != 0 && usergame->GetHealthCondition(i - people) == dead) {
            sl[i] = 0;
        }
    }
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i] != 0)
            usergame->SetHealthCondition(i - people, dead);
    }
}
// Reject a trade that exceeds capacity. Cash has no carrying limit.
// Test the proposed total before changing the wagon inventory.
int CSupplyList::CantCarry(short item, short qty)
{
    switch (item) {
    case ox:
        if (qty + usergame->GetOxen() > oxenmax)
            return 1;
        break;
    case clothes:
        if (qty + usergame->GetClothing() > clothesmax)
            return 1;
        break;
    case bullet:
        if (qty + usergame->GetBullets() > bulletsmax)
            return 1;
        break;
    case wheel:
        if (qty + usergame->GetWheels() > wheelmax)
            return 1;
        break;
    case axle:
        if (qty + usergame->GetAxles() > axlemax)
            return 1;
        break;
    case tongue:
        if (qty + usergame->GetTongues() > tonguemax)
            return 1;
        break;
    case food:
        if (qty + usergame->GetTotalFood() > foodmax)
            return 1;
        break;
    }
    return 0;
}


// USERMSG.CPP. The event dialog and the journal share the formatted list.

// One event produces two messages with the same substitutions.
// The speaker changes between the prompt and the journal.

// CUserMessage holds both the prompt and the journal entry.
//
// No pronouns have been loaded at startup. A negative voice forces
// UpdatePronouns to fetch them the first time it formats a message.
// EndOfJournal requests an extra dated line when the leader dies.
// The formatter clears that flag when it writes the journal text.
// There is no pending line at the start of a game.
CUserMessage::CUserMessage()
{
    currentvoice = -1;
    EndOfJournal = 0;
}


// USERMSG.CPP. Format dialog messages and the trail journal.


// Choose the pronouns and matching verb forms for the next pass.
//
// The dialog speaks to the player in the second person. The journal
// uses the first person. Its wording changes when the number of
// survivors falls to one.
//
// Reuse the string resources while the effective voice is unchanged.
// Each group starts with the dialog form, then the singular and plural
// journal forms. The capitalized strings have their own buffers so a
// mid-sentence substitution still uses the original spelling.
void CUserMessage::UpdatePronouns(short voice)
{
    short newvoice;

    if (voice >= 0 && voice < numvoices) {
        if (usergame->PeopleCount() > 1 && voice == firstperson)
            newvoice = firstpersonplural;
        else
            newvoice = voice;

        if (currentvoice != newvoice) {
            LoadString(Main::hInstance, (UINT)(550 + newvoice), pronoun, pronounsize);
            LoadString(Main::hInstance, (UINT)(550 + newvoice), capitalpronoun, pronounsize);
            AnsiUpperBuff(capitalpronoun, 1);
            LoadString(Main::hInstance, (UINT)(553 + newvoice), possessive, pronounsize);
            LoadString(Main::hInstance, (UINT)(556 + newvoice), passive, pronounsize);
            LoadString(Main::hInstance, (UINT)(561 + newvoice), lostword, pronounsize);
            LoadString(Main::hInstance, (UINT)(561 + newvoice), capitallost, pronounsize);
            LoadString(Main::hInstance, (UINT)(567 + newvoice), hasword, pronounsize);
            LoadString(Main::hInstance, (UINT)(564 + newvoice), isword, pronounsize);
            AnsiUpperBuff(capitallost, 1);
            currentvoice = newvoice;

            // A lone writer can refer to the named person as I.
            if (usergame->PeopleCount() == 1 && voice == firstpersonsingular)
                journalname = pronoun;
            else
                journalname = entity;
        }
    }
}

// Format the delay for the @D substitution.
// The caller passes a day count. The resource holds only the word
// after the number, so keep the formatted result in the message
// object until both versions of the message have been written.
//
// Resource 559 supplies the singular and 560 the plural. The CD
// switches only above one, so zero takes the singular form too.
//
// For a ferry crossing, SetupRiverCrossing supplies the wait here
// before offering the fare to the player. The reported delay can
// therefore appear in a question even if the player declines.

void CUserMessage::SetDelay(short d)
{
    signed char temp[8];

    LoadString(Main::hInstance, 559 + (d > 1), temp, sizeof temp);
    wsprintf((char *)delay, "%d %s", d, temp);
}

// Substitution codes in the resource text
//
//   @W  pronoun             @I  capitalized pronoun
//   @O  possessive          @U  object pronoun
//   @N  named entity        @n  journal name or first-person pronoun
//   @S  supply text         @D  formatted delay
//   @L  loss wording        @M  capitalized loss wording
//   @A  form of "be"        @H  form of "have"
//
// For each code, save a pointer in arglist and replace the two
// characters with %s. wvsprintf reads the pointers in that order.
// @2 starts a suffix shown only in the dialog. In the prompt it
// contributes an empty string. In the journal the text ends there.
//
// EndOfJournal adds a dated introduction to the first-person text.
// Advance a copy of the date so writing it cannot move the wagon
// forward by a day.
//
// The dialog buffer is returned directly. The journal buffer stays
// available through GetFinishedMessage until the next call.

// Each pass starts again with the resource text because the first
// pass has already changed the format codes into substitutions.
signed char *CUserMessage::FillInMessage(unsigned int strid)
{
    const short strsize = 256;
    signed char formatstr[strsize];
    signed char c;
    void *arglist[maxreplaceablestrings];
    signed char *ws;
    short i;
    short voice;
    CSimTime deathtime = usergame->SimTime;

    for (voice = secondperson; voice <= firstperson; ++voice) {
        UpdatePronouns(voice);
        ws = formatstr;
        if (EndOfJournal == 1 && voice != secondperson) {
            deathtime.NextDay();
            ws += LoadString(Main::hInstance, 832, ws, strsize);
            strcat(ws, "On ");
            strcat(ws, deathtime.GetDate());
            strcat(ws, ", ");
            ws += strlen(ws);
            EndOfJournal = 0;
        }
        LoadString(Main::hInstance, strid, ws, strsize);
        i = 0;
        while ((ws = (signed char *)strchr((char *)ws, '@')) != 0 && i < maxreplaceablestrings) {
            c = ws[1];
            switch (c) {
            case '2':
                if (currentvoice != secondperson) {
                    ws[0] = '\0';
                    ++ws;
                } else
                    arglist[i++] = "";
                break;
            case 'W':
                arglist[i++] = pronoun;
                break;
            case 'I':
                arglist[i++] = capitalpronoun;
                break;
            case 'O':
                arglist[i++] = possessive;
                break;
            case 'U':
                arglist[i++] = passive;
                break;
            case 'N':
                arglist[i++] = entity;
                break;
            case 'S':
                arglist[i++] = supply;
                break;
            case 'D':
                arglist[i++] = delay;
                break;
            case 'L':
                arglist[i++] = lostword;
                break;
            case 'M':
                arglist[i++] = capitallost;
                break;
            case 'n':
                arglist[i++] = journalname;
                break;
            case 'A':
                arglist[i++] = isword;
                break;
            case 'H':
                arglist[i++] = hasword;
                break;
            }
            // wvsprintf will consume one string for each substitution.
            *ws++ = '%';
            *ws++ = 's';
        }
        // Capitalize the first letter of each version independently.
        wvsprintf(GetFinishedMessage(voice), formatstr, (LPSTR)arglist);
        AnsiUpperBuff(GetFinishedMessage(voice), 1);
    }
    return message2ndPerson;
}
