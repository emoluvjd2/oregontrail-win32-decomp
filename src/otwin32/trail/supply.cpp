// USERMSG.CPP. Build the list for the supply dialog and journal.
#include "../app/main.h"
#include <windows.h>
#include <string.h>

#include "../trade/trade_adjustment_list.h"
#include "usermsg.h"
#include "usergame.h"

const int people = 8, peoplemax = 5;
const int kSupplyNames = 900;

// The event dialog and the journal share this buffer.
static char supplylist[320];

CSupplyList::CSupplyList()
{
    short i;
    for (i = 0; i < people + peoplemax; ++i)
        sl[i] = 0;
}

// Build the supply and casualty lines for the current event.
// Party slots append the caller's note to the traveler's name. Return the
// line count so the event dialog can reserve enough space.
short CSupplyList::FillInSupplies(const char *note)
{
    short i, plural, copied;
    char *s = supplylist;
    char tempstring[40];
    short lines = 0;

    // s points to the next free character. Each formatted line contributes
    // its own newline. Drop the last newline before storing the message.
    *s = '\0';
    // Each supply has two consecutive names, singular first.
    for (i = 0; i < people; ++i) {
        if (sl[i]) {
            plural = sl[i] > 1 ? 1 : 0;
            LoadString(Main::hInstance, kSupplyNames + i * 2 + plural, tempstring, sizeof tempstring - 1);
            copied = wsprintf(s, "     %d %s\n", sl[i], tempstring);
            s += copied;
            ++lines;
        }
    }
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i]) {
            copied = wsprintf(s, "     %s %s\n", CUserGame::usergame->GetName(i - people), note);
            s += copied;
            ++lines;
        }
    }
    if (lines) {
        *--s = '\0';
    }
    CUserMessage::usermessage.SetSupply(supplylist);
    return lines;
}
