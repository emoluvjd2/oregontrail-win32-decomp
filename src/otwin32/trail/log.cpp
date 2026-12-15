#define WIN32_LEAN_AND_MEAN
// LOG.CPP. The journal edit control is backed by a 32,000-byte global buffer.
#include <windows.h>
#include <string.h>
#include "trail_journal_state.h"
#include "log.h"
#include "../app/main.h"
#include "usergame.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma intrinsic(memcpy)
#pragma intrinsic(memset)
#pragma intrinsic(strlen, strcmp, strcpy)

struct LogRes {
    short id;
    short x;
    short y;
    short width;
    short height;
};

typedef char LogResSizeCheck[sizeof(LogRes) == 10 ? 1 : -1];

HLOCAL LogClass::hLogBuf = 0;
HWND LogClass::hLogWnd = 0;
HGLOBAL LogClass::hLogEntries = 0;
static int BoxHeight = 0;

#pragma optimize("s", off)
#pragma optimize("t", on)

// Clear the journal for a new game even when the previous game's buffer is still allocated.
int NewGlobalLogBuf()
{
    if (!LogClass::hLogEntries) {
        LogClass::hLogEntries = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, LogClass::capacity);
        if (!LogClass::hLogEntries) {
            MessageBoxA(0, OT_TEXT_JOURNAL_ALLOC, "memory error", MB_OK);
            PostQuitMessage(0);
            return 0;
        }
    }

    void* logentries = GlobalLock(LogClass::hLogEntries);
    memset(logentries, 0, LogClass::capacity);
    GlobalUnlock(LogClass::hLogEntries);
    return 1;
}

void DeleteGlobalLogBuf()
{
    if (LogClass::hLogEntries) {
        GlobalUnlock(LogClass::hLogEntries);
        GlobalFree(LogClass::hLogEntries);
        LogClass::hLogEntries = 0;
    }
}

// LOG.CPP. Edit control subclass (Win16 17:00a7).
FARPROC DefEditWndProc;

LRESULT CALLBACK LogWndProc(
    HWND hWnd,
    UINT iMessage,
    WPARAM wParam,
    LPARAM lParam)
{
    const int MODIFIED = EN_JOURNAL_MODIFIED;
    int id;

    switch (iMessage) {
    case WM_KILLFOCUS:
        if (SendMessageA(hWnd, EM_GETMODIFY, 0, 0) != 0) {
            Main::newLogData = 1;
            Main::newGameData = 1;
            id = GetDlgCtrlID(hWnd);
            PostMessageA(
                GetParent(hWnd),
                WM_COMMAND,
                MAKEWPARAM(id, MODIFIED),
                (LPARAM)hWnd);
        } else {
            // The original reads id here even though only the modified branch sets it.
            PostMessageA(
                GetParent(hWnd),
                WM_COMMAND,
                MAKEWPARAM(id, EN_KILLFOCUS),
                (LPARAM)hWnd);
        }
        break;

    case WM_VSCROLL:
        if (IsWindow((HWND)lParam) == 0) {
            if (GetFocus() != hWnd) {
                SetFocus(hWnd);
            }
        }
        break;
    }

    return CallWindowProcA(
        DefEditWndProc,
        hWnd,
        iMessage,
        wParam,
        lParam);
}

// LOG.CPP lines 124-177. A new date starts a separate journal heading.
int LogClass::AddEntry(char* entry)
{
    int indent = 4;
    int i;
    unsigned int len;
    const char* dateStr;
    unsigned int newLogLen;

    if (strlen(entry) == 0)
        return 0;
    ResetCaret();

    if (strcmp(CUserGame::usergame->LogTime.GetDate(), CUserGame::usergame->SimTime.GetDate())) {
        CUserGame::usergame->LogTime = CUserGame::usergame->SimTime;
        dateStr = CUserGame::usergame->LogTime.GetDate();
        len = strlen(dateStr);

        newLogLen = GetWindowTextLengthA(hLogBox) + len + 2;
        if (newLogLen >= capacity) {
            if (!HandleOverflow())
                return 0;
        }
        SendMessageA(hLogBox, WM_CHAR, '\r', 0);
        for (i = 0; i < len; ++i)
            SendMessageA(hLogBox, WM_CHAR, dateStr[i], 0);
        SendMessageA(hLogBox, WM_CHAR, '\r', 0);
    }

    len = strlen(entry);
    newLogLen = GetWindowTextLengthA(hLogBox) + len + indent + 1;
    if (newLogLen >= capacity) {
        if (!HandleOverflow())
            return 0;
    }

    for (i = 0; i < indent; ++i)
        SendMessageA(hLogBox, WM_CHAR, ' ', 0);
    for (i = 0; i < len; ++i)
        SendMessageA(hLogBox, WM_CHAR, entry[i], 0);
    SendMessageA(hLogBox, WM_CHAR, '\r', 0);
    PostMessageA(hLogBox, EM_EMPTYUNDOBUFFER, 0, 0);

    strcpy(entry, "");
    Main::newLogData = 1;
    Main::newGameData = 1;
    return 1;
}

void LogClass::Display(HDC hParentDC)
{
    if (!IsWindowVisible(hLogBox))
        ShowWindow(hLogBox, SW_SHOW);
}

// Pause visible travel and ask before discarding the oldest 1,000 bytes of the journal.
int LogClass::HandleOverflow()
{
    enum { WM_PAUSE_TRAVEL = WM_USER + 100 };
    if (IsWindowVisible(GetParent(hLogBox)))
        SendMessageA(GetParent(hLogBox), WM_PAUSE_TRAVEL, 0, 0);

    if (MessageBoxA(0, OT_TEXT_JOURNAL_TRIM, OT_TEXT_JOURNAL_FULL, MB_YESNO) == IDYES) {
        MakeSpace(1000);
        return 1;
    }

    MessageBoxA(0, OT_TEXT_JOURNAL_DELETE, OT_TEXT_JOURNAL_FULL, MB_OK);
    if (IsWindowVisible(hLogBox))
        SetFocus(hLogBox);
    return 0;
}

LogClass::LogClass(
    HMODULE p_hInstance,
    HWND p_hParent,
    LPCSTR p_res)
{
    HGLOBAL hGlobal = LoadResource(p_hInstance,
        FindResourceA(p_hInstance, p_res, MAKEINTRESOURCE(0x07d5)));
    if (hGlobal == 0) {
        MessageBoxA(
            p_hParent,
            OT_TEXT_JOURNAL_RESOURCE,
            "LogClass constructor",
            0);
        return;
    }

    const LogRes* logRes = static_cast<const LogRes*>(LockResource(hGlobal));
    rect.left = logRes->x;
    rect.top = logRes->y;
    rect.right = logRes->x + logRes->width;
    rect.bottom = logRes->y + logRes->height;

    if (OpenClipboard(p_hParent) != 0) {
        EmptyClipboard();
        CloseClipboard();
    }

    BoxHeight = logRes->height - 6;

    hLogWnd =
        (hLogBox = CreateWindowExA(
            0,
            "edit",
            0,
            WS_CHILD | WS_VSCROLL | ES_WANTRETURN | ES_AUTOVSCROLL | ES_MULTILINE,
            logRes->x + 3,
            logRes->y + 3,
            logRes->width - 6,
            BoxHeight,
            p_hParent,
            (HMENU)(int)logRes->id,
            (HMODULE)Main::hInstance,
            0));
    if (hLogBox == 0) {
        MessageBoxA(
            p_hParent,
            OT_TEXT_JOURNAL_WINDOW,
            "LogClass constructor",
            0);
        FreeResource(hGlobal);
        return;
    } else {
        SendMessageA(
            hLogBox,
            WM_SETFONT,
            (WPARAM)Main::hSmallFont,
            0);

        LPCSTR logEntries =
            (LPCSTR)GlobalLock(hLogEntries);
        SetWindowTextA(hLogBox, logEntries);

        // EM_GETHANDLE returns the edit buffer handle. A zero result keeps
        // the journal on the global text path when it is saved or exported.
        hLogBuffer = (HLOCAL)SendMessageA(hLogBox, EM_GETHANDLE, 0, 0);
        hLogBuf = hLogBuffer;

        GlobalUnlock(hLogEntries);

        SendMessageA(hLogBox, EM_LIMITTEXT, 0x7cff, 0);

        DefEditWndProc =
            (FARPROC)GetWindowLongA(hLogBox, GWL_WNDPROC);
        NewWndProcInst = (LONG)LogWndProc;
        SetWindowLongA(
            hLogBox,
            GWL_WNDPROC,
            (LONG)LogWndProc);

        ResetCaret();
    }
    FreeResource(hGlobal);
}

// Preserve edits in the shared buffer before closing the journal window.
LogClass::~LogClass()
{
    char* logEntries = static_cast<char*>(GlobalLock(hLogEntries));
    if (logEntries != 0) {
        int textsize = GetWindowTextLengthA(hLogBox);
        GetWindowTextA(hLogBox, logEntries, textsize + 1);
        GlobalUnlock(hLogEntries);
    }

    hLogBuf = 0;
    hLogWnd = 0;
    DestroyWindow(hLogBox);
}

void LogClass::MakeSpace(unsigned int bytes)
{
    char* logEntries = static_cast<char*>(GlobalLock(hLogEntries));
    if (logEntries) {
        int textsize = GetWindowTextLengthA(hLogBox);
        GetWindowTextA(hLogBox, logEntries, textsize);

        // The original VC4 intrinsic copies forward from the higher address.
        memcpy(logEntries, logEntries + bytes, capacity - bytes);
        memset(logEntries + capacity - bytes, 0, bytes);

        SetWindowTextA(hLogBox, logEntries);
        SendMessageA(hLogBox, EM_LIMITTEXT, capacity - 1, 0);
        ResetCaret();
        GlobalUnlock(hLogEntries);
    }
}

void LogClass::ResetCaret()
{
    unsigned int len = GetWindowTextLengthA(hLogBox);

    SendMessageA(hLogBox, EM_SETSEL, len, len);
    SendMessageA(hLogBox, EM_SCROLLCARET, 0, 0);
}

#pragma optimize("", on)
