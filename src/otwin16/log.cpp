// Display the journal and edit the player's entries.

#include <string.h>

#include <windows.h>
#include <mmsystem.h>


#include "usergame.h"
#include "constant.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "log.h"

// The journal follows the simulation calendar. Several events can
// occur on a single day, so the party records the date of the last
// entry in LogTime. A new heading is needed only when SimTime has
// advanced beyond that date.
//
// Entries can also come from the keyboard. The journal watches for
// a change of focus so the travel window can resume adding entries
// after the player finishes typing. A change marks both the journal
// and the saved game as needing an update.
//
// The edit control and the saved journal have different lifetimes.
// LOG.H declares the handles shared with the save and export code.
// Each window gets a local buffer while the global block survives
// until the game releases the journal.

// LogWndProc intercepts a few messages sent to the edit control.
// Windows still needs to handle the rest. Save the previous window
// procedure so the journal can pass those messages on.

FARPROC DefEditWndProc;  // Original edit-control procedure, saved before subclassing.

HLOCAL hLogBuf = 0;
HWND hLogWnd = 0;

// The global journal survives closing and reopening the travel window.
HGLOBAL hLogEntries = 0;
static int BoxHeight = 0;  // Height of the edit control inside its frame.

// The journal has two copies while the travel window is open.
//
// hLogEntries owns the text between visits to the trail. It survives
// the edit window so the next visit can restore the journal.
//
// hLogBuf belongs to the edit control. SaveGame and ExportLog read
// that handle while the player can still edit the text. The journal
// copies the final text back before the control goes away.
//
// Start a new journal with an empty string. A second trip can reuse
// the same global allocation. If the first allocation fails, Windows
// receives a quit message and the caller gets a failure result.
int NewGlobalLogBuf()
{
    if (!hLogEntries) {
        if ((hLogEntries = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, LogClass::logCapacity)) == 0) {
            MessageBox(0, OT_TEXT_JOURNAL_ALLOC, "memory error", MB_OK);
            PostQuitMessage(0);
            return 0;
        }
    }
    void *logentries = GlobalLock(hLogEntries);
    memset(logentries, 0, LogClass::logCapacity);
    GlobalUnlock(hLogEntries);
    return 1;
}

// Discard the saved text when the game shuts down.
void DeleteGlobalLogBuf()
{
    if (hLogEntries) {
        GlobalUnlock(hLogEntries);
        GlobalFree(hLogEntries);
        hLogEntries = 0;
    }
}

// Subclass the journal's edit control to pass focus changes to the
// travel window. The modified case marks both the game and journal
// for saving and sends a private notification instead of EN_KILLFOCUS.
//
// The original assigns id only when the user has changed the text.
// Otherwise the notification passes the previous value in that stack slot.
long far pascal LogWndProc(HWND hWnd, unsigned int iMessage,
                           unsigned int wParam, long lParam)
{
    int id;

    switch (iMessage) {
    case WM_KILLFOCUS:
        if (SendMessage(hWnd, EM_GETMODIFY, 0, 0L)) {
            Main::newLogData = 1;
            Main::newGameData = 1;
            id = GetDlgCtrlID(hWnd);
            PostMessage(GetParent(hWnd), WM_COMMAND, id,
                        (long)hWnd + ((long)EN_JOURNAL_MODIFIED << 16));
        } else {
            PostMessage(GetParent(hWnd), WM_COMMAND, id,
                        (long)hWnd + ((long)EN_KILLFOCUS << 16));
        }
        break;
    case WM_VSCROLL:
        if (!IsWindow(HIWORD(lParam)) &&
            GetFocus() != hWnd) {
            // Give the journal keyboard focus when its scrollbar moves.
            SetFocus(hWnd);
        }
        break;
    }

    return CallWindowProc(DefEditWndProc, hWnd, iMessage, wParam, lParam);
}

// Each game day has a heading. Entries below it are indented four
// spaces. Send characters through the edit control so the text appears
// at its current insertion point.
//
// The heading and entry each need room for their own carriage returns.
// HandleOverflow lets the player decide whether to discard old text.
// On success clear the caller's string and mark the journal as changed.
int LogClass::AddEntry(signed char *entry)
{
    const int indent = 4;
    int i;
    unsigned int len;
    signed char *dateStr;
    unsigned int newLogLen;

    // An empty entry must not advance LogTime or create a heading.
    if (strlen(entry) == 0)
        return 0;

    // Add the date only once even if several events occur today.
    if (strcmp(usergame->LogTime.GetDate(), usergame->SimTime.GetDate())) {
        usergame->LogTime = usergame->SimTime;
        dateStr = (signed char *)usergame->LogTime.GetDate();
        len = strlen(dateStr);

        newLogLen = GetWindowTextLength(hLogBox) + len + 2;
        if (newLogLen >= logCapacity) {
            if (!HandleOverflow())
                return 0;
        }
        SendMessage(hLogBox, WM_CHAR, '\r', 0);
        for (i = 0; i < len; ++i)
            SendMessage(hLogBox, WM_CHAR, dateStr[i], 0);
        SendMessage(hLogBox, WM_CHAR, '\r', 0);
    }

    // Leave space for the indentation and the final carriage return.
    len = strlen(entry);

    newLogLen = GetWindowTextLength(hLogBox) + len + indent + 1;
    if (newLogLen >= logCapacity) {
        if (!HandleOverflow()) return 0;
    }

    for (i = 0; i < indent; ++i)
        SendMessage(hLogBox, WM_CHAR, ' ', 0);
    for (i = 0; i < len; ++i)
        SendMessage(hLogBox, WM_CHAR, entry[i], 0);

    SendMessage(hLogBox, WM_CHAR, '\r', 0);

    // The edit control should not undo a game-generated entry.
    PostMessage(hLogBox, EM_EMPTYUNDOBUFFER, 0, 0);

    // The caller can now build the next entry in this buffer.
    strcpy(entry, "");

    Main::newLogData = 1;
    Main::newGameData = 1;
    return 1;
}

// The journal is a child window. It paints itself when shown, so the
// parent's drawing context hParentDC is unused here.
//
// The constructor fills the control while it is still hidden. Later
// redraws of the travel scene leave the control visible.
void LogClass::Display(HDC hParentDC)
{
    // Avoid another show request when the window is already visible.
    if (!IsWindowVisible(hLogBox)) {
        ShowWindow(hLogBox, SW_SHOW);
    }
}

enum { WM_PAUSE_TRAVEL = 0x464 };

// Ask whether to discard the first thousand bytes when the journal fills.
int LogClass::HandleOverflow()
{
    int retval;

    if (IsWindowVisible(GetParent(hLogBox)))
        SendMessage(GetParent(hLogBox), WM_PAUSE_TRAVEL, 0, 0L);
    if (MessageBox(0,
                      OT_TEXT_JOURNAL_TRIM,
                   OT_TEXT_JOURNAL_FULL, MB_YESNO) == IDYES) {
        MakeSpace(1000);

        // The pending entry can now be appended.
        retval = 1;
    } else {
        MessageBox(0, OT_TEXT_JOURNAL_DELETE, OT_TEXT_JOURNAL_FULL, 0);
        if (IsWindowVisible(hLogBox))
            SetFocus(hLogBox);
        retval = 0;
    }

    return retval;
}

// Resource type 2005 supplies the control ID and its rectangle.
// The journal is a multiline edit control inset by three pixels on
// every side. Its text is restored from the saved global buffer.
LogClass::LogClass(HINSTANCE p_hInstance, HWND p_hParent, unsigned int p_res)
{
    // LockResource gives us a pointer to the layout. Keep the handle
    // to release the resource even if CreateWindow fails.
    HGLOBAL hGlobal;
    LogRes *logRes;

    // Borland 3.1 reads p_res as a resource ID in the far pointer's low word.
    if ((hGlobal = LoadResource(p_hInstance,
            FindResource(p_hInstance, (LPCSTR)p_res,
                         MAKEINTRESOURCE(2005)))) == 0) {
        MessageBox(p_hParent, OT_TEXT_JOURNAL_RESOURCE,
                   "LogClass constructor", MB_OK);
        return;
    }

    logRes = (LogRes *)LockResource(hGlobal);

    rect.left = logRes->x;
    rect.top = logRes->y;
    rect.right = logRes->x + logRes->width;
    rect.bottom = logRes->y + logRes->height;

    // The CD clears the clipboard when the journal opens.
    if (OpenClipboard(p_hParent)) {
        EmptyClipboard();
        CloseClipboard();
    }
    BoxHeight = logRes->height - 6;

    // Keep the handle available to the save and export commands.
    hLogWnd = hLogBox = CreateWindow("edit", 0,
        WS_CHILD | WS_VSCROLL | ES_WANTRETURN | ES_AUTOVSCROLL | ES_MULTILINE,
        logRes->x + 3,
        logRes->y + 3,
        logRes->width - 6,
        BoxHeight,
        p_hParent,
        (HMENU)logRes->id,
        Main::hInstance,
        0);

    if (!hLogBox) {
        MessageBox(p_hParent, OT_TEXT_JOURNAL_WINDOW,
                   "LogClass constructor", MB_OK);
        FreeResource(hGlobal);
        return;
    }

    // The edit control keeps its own copy of the saved journal text.
    SendMessage(hLogBox, WM_SETFONT, Main::hSmallFont, 0L);

    signed char *logEntries = GlobalLock(hLogEntries);
    SetWindowText(hLogBox, logEntries);
    hLogBuf = hLogBuffer = (HLOCAL)SendMessage(hLogBox, EM_GETHANDLE, 0, 0L);
    GlobalUnlock(hLogEntries);

    // Reserve the last byte for the terminating zero.
    SendMessage(hLogBox, EM_LIMITTEXT, logCapacity - 1, 0L);

    // Save the procedure instance but install LogWndProc itself.
    DefEditWndProc = (FARPROC)GetWindowLong(hLogBox, GWL_WNDPROC);
    NewWndProcInst = MakeProcInstance((FARPROC)LogWndProc, Main::hInstance);
    SetWindowLong(hLogBox, GWL_WNDPROC, (long)LogWndProc);

    // Append subsequent entries at the end of the restored text.
    ResetCaret();

    FreeResource(hGlobal);
}

// Keep the text in global memory between visits to the travel window.
//
// Clear both public handles before removing the edit control so
// SaveGame and ExportLog read from the saved buffer next time.
LogClass::~LogClass()
{
    signed char *logEntries;
    int textsize;

    // GetWindowTextLength excludes the terminating zero. Include
    // that byte in the maximum size passed to GetWindowText below.

    if ((logEntries = GlobalLock(hLogEntries)) != 0) {
        textsize = GetWindowTextLength(hLogBox);
        GetWindowText(hLogBox, logEntries, textsize + 1);
        GlobalUnlock(hLogEntries);
    }

    hLogWnd = hLogBuf = 0;
    FreeProcInstance(NewWndProcInst);
    DestroyWindow(hLogBox);
}

// Drop bytes from the start and move the remaining text to the front.
// The CD uses memcpy on overlapping ranges, then clears the tail of
// the 32000-byte global buffer. Reset the edit limit after replacing
// the text so the next append still has room for its terminator.
void LogClass::MakeSpace(unsigned int bytes)
{
    signed char *logEntries;
    int textsize;

    if ((logEntries = GlobalLock(hLogEntries)) != 0) {
        textsize = GetWindowTextLength(hLogBox);
        GetWindowText(hLogBox, logEntries, textsize);
        memcpy(logEntries, logEntries + bytes, logCapacity - bytes);
        memset(logEntries + (logCapacity - bytes), 0, bytes);
        SetWindowText(hLogBox, logEntries);
        SendMessage(hLogBox, EM_LIMITTEXT, logCapacity - 1, 0L);
        ResetCaret();
        GlobalUnlock(hLogEntries);
    }
}

// ReadLog only tests the file name. It never opens the file.
// An empty name tells the caller that no file has been selected.

int LogClass::ReadLog(signed char *fileName)
{
    if (strlen(fileName) == 0)
        return 0;
    else
        return 1;
}


// New entries are appended after the text already in the control.
// An empty selection at the end puts the caret after the last journal
// entry. Win16 packs the start and end positions into a single argument.
void LogClass::ResetCaret()
{
    // The length excludes the terminating zero.
    int len = GetWindowTextLength(hLogBox);
    SendMessage(hLogBox, EM_SETSEL, 0, MAKELPARAM(len, len));
}
