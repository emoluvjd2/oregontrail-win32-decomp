// USERMSG.CPP, lines 52-82. Build the supply and casualty lines for the
// current event. Each nonzero goods slot selects a singular or plural name.
// Party slots append the caller's note to the traveler's name. Return the
// line count so the event dialog can reserve enough space.
short CSupplyList::FillInSupplies(const char *note)
{
    short i, plural, copied;
    // Keep the VC4 stack layout and the Win16 declaration order.
    char *s = supplylist;
    char tempstring[40];
    short lines = 0;

    // s points to the next free character. Each formatted line contributes
    // its own newline. Drop the last newline before storing the message.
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
