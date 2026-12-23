#ifndef OTWIN16_RNDEVENT_H
#define OTWIN16_RNDEVENT_H

// RNDEVENT.H. An event can be pending without a dialog on screen.
// DaysEvents schedules handlers. GenerateRandomEvents checks the time
// and wagon state before running each one. TellTheUser sends a pointer
// to the travel window. The dialog records the player's answer and uses
// logsummary for the journal.

// The travel dialog reads the result after the handler returns.
// It uses extralines to leave room for a list of lost supplies.
// A recovery notice can name one traveler even when several
// people recover on the same day.
//
// The river model sets crossinganimation separately. Several
// outcomes use the same scene but record different supply losses.


// Handler IDs run from 1 through 34. Slot zero stays empty.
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

// The travel dialog reads these after the handler returns.
extern CurrentEvent currentevent;
extern int crossinganimation;

// NewGame clears all pending events in this inclusive range.
extern const int firstevent, lastevent;

extern "C" {
    void initevents();
    void cleanupevents();
    void SetEvent(int e);
    void ClearEvent(int e);
}

// Recovery and drowning notices remember which traveler to name.
void pascal SetWellEvent(short v);
void pascal SetDrowningEvent(short v);

// The daily roll sets flags. The travel window dispatches them in
// event number order at the requested time of day.
extern "C" {
    void DaysEvents();
    int GenerateRandomEvents(HWND hwnd, unsigned int time);
    char *raftaccident();
}

#endif
