#ifndef OTWIN16_LOG_H
#define OTWIN16_LOG_H

#include "oregon.h"

class RaisedPanel;

// When the journal loses focus, LogWndProc checks the edit control's
// modified flag. If set, it posts this notification to the travel
// window so the next entry will begin at the end of the journal.
enum { EN_JOURNAL_MODIFIED = WM_USER + 2 };

// The File menu can create a journal before the travel window opens.
int NewGlobalLogBuf();
void DeleteGlobalLogBuf();

// SaveGame and ExportLog use the current edits while the journal is open.
// Once the window closes, they read the global copy instead.
extern HLOCAL hLogBuf;       // Handle returned by EM_GETHANDLE.
extern HWND hLogWnd;         // Edit control queried for the text length.
extern HGLOBAL hLogEntries;  // Saved text between visits to the window.


// The five words in resource type 2005 describe the journal frame.
struct LogRes {
    int id;
    int x, y;
    int width, height;
};

// TravelClass requests resource 4001. Its first word is the control ID,
// 4350. The remaining words describe the outer frame in client pixels.
// The constructor insets the edit control by three pixels on each side.
// Travel leaves the frame alone when it repaints the route.
//
// The edit control owns a local buffer. The destructor copies its text
// to hLogEntries before closing. The 32,000 bytes include the final zero.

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
// LogClass occupies 20 bytes in the Win16 build.

// File operations share the journal and its owner window.
int LoadGame(HWND hWnd);
int SaveGame(HWND hWnd);
int ExportLog(HWND hWnd);

#endif
