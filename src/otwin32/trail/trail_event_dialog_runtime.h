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

// These sentinels belong to different fields. Before the dialog opens,
// answer requests Yes/No and a negative guidebookpage omits the Guide button.
enum EventDialogOption {
    kAskYesNo = -1,
    kNoGuidePage = -1
};

// Each question and notice has a second template with a Guide button.
#define DLG_EVENT_OK             246
#define DLG_EVENT_OK_GUIDE       247
#define DLG_EVENT_YESNO          248
#define DLG_EVENT_YESNO_GUIDE    249

#endif
