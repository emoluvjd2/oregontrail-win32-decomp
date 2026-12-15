#ifndef OTWIN16_LOG_H
#define OTWIN16_LOG_H

#include "oregon.h"

class RaisedPanel;

// When the journal loses focus, LogWndProc checks the edit control's
// modified flag. If set, it posts this notification to the travel
// window so the next entry will begin at the end of the journal.
enum { EN_JOURNAL_MODIFIED = WM_USER + 2 };

// The title and file menus can start a journal before the travel
// window exists. Its text survives closing and reopening that window.
int NewGlobalLogBuf();
void DeleteGlobalLogBuf();

// LogRes is the five-word layout stored in the EXE under resource
// type 2005. TravelClass requests resource 4001, whose first word
// gives the child edit control its own ID, 4350.

// The rectangle describes the outer frame in parent client pixels.
// The constructor insets the edit control by three pixels on each
// side. The travel window excludes that area when painting.
struct LogRes {
    int id;
    int x, y;
    int width, height;
};
typedef char LogResSize[sizeof(LogRes) == 10 ? 1 : -1];

// The edit control owns a local buffer while the journal is open.
// Its handle comes from EM_GETHANDLE. The destructor copies the text
// back to the global buffer before destroying the control.

// SaveGame and ExportLog use hLogWnd and hLogBuf to read current edits.
// When these handles are zero, both routines read hLogEntries instead.
// The 32,000-byte allocation includes the terminating zero.
class LogClass {
    HWND hLogBox;
    unsigned int hLogBuffer;
    FARPROC NewWndProcInst;
    RaisedPanel *panel;

public:
    tagRECT rect;

    enum { logCapacity = 32000 };

    LogClass(HINSTANCE p_hInstance, HWND p_hParent, unsigned int p_res);
    ~LogClass();
    int AddEntry(signed char *entry);
    void Display(HDC hParentDC);
    int HandleOverflow();
    void MakeSpace(unsigned int bytes);
    int ReadLog(signed char *fileName);

    // The CD class record lists these three methods without linked bodies.
    int RestoreLog();
    int SaveLog();
    int WriteLog(signed char *fileName);

    void ResetCaret();
};
typedef char LogSize[sizeof(LogClass) == 20 ? 1 : -1];

// File operations share the journal and its owner window.
int LoadGame(HWND hWnd);
int SaveGame(HWND hWnd);
int ExportLog(HWND hWnd);

#endif
