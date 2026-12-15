#ifndef OTWIN16_JOURNAL_H
#define OTWIN16_JOURNAL_H
#include <windows.h>
struct Journal {
    static HLOCAL hLogBuf;       // Text owned by the active edit control.
    static HWND hLogWnd;         // Edit control used to query the current length.
    static HGLOBAL hLogEntries;  // Saved text between visits to the travel window.
};
#endif
