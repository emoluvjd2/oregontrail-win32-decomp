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
            copied = wsprintf(s, "     %s %s\n", Game::usergame->GetName(i - people), note);
            s += copied;
            ++lines;
        }
    }
    if (lines)
        *--s = '\0';  // Drop the final newline.
    Messages::usermessage.SetSupply(supplylist);
    return lines;
}
