#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "loadsave.h"
#include "oregon.h"
#include "application_runtime_lifecycle.h"

// OREGON.CPP, lines 1646-1725. WM_COMMAND supplies the File menu ID in
// the low word of menuItem. The control handle in lParam is unused.
// At Willamette Valley, New, Load, Close and Exit queue the score screen
// and return immediately. The original command is not queued again.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "../trail/log.h"
#include "application_messages.h"

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma code_seg(".text")

int MainWindow::ProcessFileMenu(unsigned int menuItem, long lParam)
{
    switch (LOWORD(menuItem)) {
    case IDM_NEWGAME:
        if (CheckScore() != 0) {
            PostMessageA(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            return 0;
        }
        PostMessageA(hWnd, OTM_NEW_JOURNEY, 0, 0);
        return 0;

    case IDM_LOADGAME:
        if (CheckScore() != 0) {
            PostMessageA(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            return 0;
        }
        if (appState == kDeathState ||
            appState == kWillametteValleyState ||
            appState == kScoreState) {
            CheckLogSave();
        }
        // Prepare the journal before opening the file picker. This clears
        // even a reused buffer. Release it whenever LoadGame returns zero.
        if (NewGlobalLogBuf() == 0) {
            return 0;
        }
        if (LoadGame(hWnd) != 0) {
            PostMessageA(hWnd, OTM_SHOW_TRAIL, 0, 0);
            return 0;
        }
        DeleteGlobalLogBuf();
        return 0;

    // Both save commands pause the modeless dialog synchronously. Clear
    // only the flag for a successful save, then check the window again.
    // Queue the timer restart even when the player canceled the dialog.
    case IDM_SAVEGAME:
        if (IsWindow(Main::hNonModalDlg) != 0) {
            SendMessageA(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        }
        if (SaveGame(hWnd) != 0) {
            Main::newGameData = 0;
        }
        if (IsWindow(Main::hNonModalDlg) != 0) {
            PostMessageA(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            return 0;
        }
        break;

    case IDM_SAVELOG:
        if (IsWindow(Main::hNonModalDlg) != 0) {
            SendMessageA(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        }
        if (ExportLog(hWnd) != 0) {
            Main::newLogData = 0;
        }
        if (IsWindow(Main::hNonModalDlg) != 0) {
            PostMessageA(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            return 0;
        }
        break;

    // Close returns to the title screen and leaves the main window alive.
    case IDM_CLOSE:
        if (CheckScore() != 0) {
            PostMessageA(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            return 0;
        }
        if (CheckGameSave() != 0) {
            CleanupChildren();
            PostMessageA(hWnd, OTM_SHOW_TITLE, 0, 0);
            return 0;
        }
        break;

    // Exit checks for a pending end-of-game journal on both paths.
    // The journal prompt cannot veto an exit approved by CheckGameSave.
    case IDM_EXIT:
        if (CheckScore() != 0) {
            PostMessageA(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            return 0;
        }
        if (CheckGameSave() != 0) {
            if (appState == kDeathState ||
                appState == kWillametteValleyState ||
                appState == kScoreState) {
                CheckLogSave();
            }
            DestroyWindow(hWnd);
            return 0;
        }
        if (appState == kDeathState ||
            appState == kWillametteValleyState ||
            appState == kScoreState) {
            CheckLogSave();
        }
        break;
    }

    return 0;
}

#pragma code_seg()
#pragma optimize("", on)
