#ifndef OTWIN16_RNDEVENT_H
#define OTWIN16_RNDEVENT_H

// RNDEVENT.H. An event can be pending without a dialog on screen.
// DaysEvents schedules handlers. GenerateRandomEvents checks the time
// and wagon state before running each one.
//
// The handler changes the party and fills in the record below.
// TellTheUser sends the travel window a pointer to this record.
// The event dialog uses summary for the player and writes the choice
// back to answer. The travel window reads logsummary for the journal.
//
// The crossing model also builds messages here. The supply list
// sets extralines to make room for each separate item lost.
//
// Handler IDs run from 1 through 34. They index the events array and
// select the resource with the event defaults. Slot zero is unused.
// The array has room for the highest ID plus that empty slot.

const int eventtypes = 35;

// The message pointers refer to the two buffers in CUserMessage.
// Keep them separate because they use different pronouns.
class CurrentEvent {
public:
    int eventID;
    unsigned int smallbmp, bigbmp, digiID, midiID, eventnamestring;
    signed char *summary, *logsummary;
    int answer, guidebookpage, extralines;
};
typedef char CurrentEventSize[sizeof(CurrentEvent) == 26 ? 1 : -1];

#ifndef OTWIN_GROUPED
#include <windows.h>
#endif

// USERGAME creates the handlers before resetting the party.
// A recovery or drowning notice also remembers which traveler to name.
void initevents();
void cleanupevents();
void SetEvent(int e);
void ClearEvent(int e);
void pascal SetWellEvent(short v);
void pascal SetDrowningEvent(short v);

// The daily roll sets flags. The travel window dispatches them in
// event number order at the requested time of day.
void DaysEvents();
int GenerateRandomEvents(HWND hwnd, unsigned int time);

// Rafting reports its losses directly to the caller.
char *raftaccident();

#endif
