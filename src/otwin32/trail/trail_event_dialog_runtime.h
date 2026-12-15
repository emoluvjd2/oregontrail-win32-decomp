#ifndef OTWIN_TRAIL_EVENT_DIALOG_RUNTIME_H
#define OTWIN_TRAIL_EVENT_DIALOG_RUNTIME_H

// RNDEVENT.CPP. Win95 keeps the 16-bit event and response fields.
// Five resource numbers widen to 32 bits. The two text pointers stay four bytes.
#pragma pack(push, 1)
struct CurrentEvent {
    short eventID;
    unsigned int smallbmp, bigbmp, digiID, midiID, eventnamestring;
    const char *summary, *logsummary;
    short answer, guidebookpage, extralines;

    static CurrentEvent currentevent;
    static void* mainwind;
};
#pragma pack(pop)

typedef char CurrentEventSize[sizeof(CurrentEvent) == 36 ? 1 : -1];

#endif
