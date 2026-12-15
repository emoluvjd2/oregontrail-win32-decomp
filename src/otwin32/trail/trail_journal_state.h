#ifndef OTWIN_TRAIL_JOURNAL_STATE_H
#define OTWIN_TRAIL_JOURNAL_STATE_H

// Sent by the journal edit procedure when an edit changes the log.
#define EN_JOURNAL_MODIFIED 0x0402

struct RaisedPanel;

struct TrailWindowRect {
    long left, top, right, bottom;
};

struct LogClass {
    void* hLogBox;
    void* hLogBuffer;
    long NewWndProcInst;
    RaisedPanel* panel;
    TrailWindowRect rect;

    // The global buffer survives the edit control. Load and save use all three
    // handles. Win16 records them at file scope. Win95 ownership is inferred.
    static void* hLogBuf;
    static void* hLogWnd;
    static void* hLogEntries;
    enum { capacity = 32000 };

    LogClass(void* module, void* parent, const char* descriptor_id);
    ~LogClass();
    int AddEntry(char* text);
    void Display(void* hDC);
    int HandleOverflow();
    void MakeSpace(unsigned int bytes);
    void ResetCaret();
};

typedef char LogClassSizeCheck[sizeof(LogClass) == 0x20 ? 1 : -1];

#endif
