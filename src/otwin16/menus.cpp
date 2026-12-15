// OREGON.CPP, lines 1610-1821 and 1851-2016.
#include "window.h"
#include "log.h"
#include "oregon.h"

long MainWindow::ProcessEditMenu(unsigned int menuItem, long lParam)
{
    // Edit commands belong to the journal control.
    // The rest of the game has no active text selection.

    if (!IsWindow(hEditBox))
        return 0;

    switch (menuItem) {
    case IDM_UNDO:
        PostMessage(hEditBox, EM_UNDO, 0, 0);
        break;

    case IDM_CUT:
        PostMessage(hEditBox, WM_CUT, 0, 0);
        break;

    case IDM_COPY:
        PostMessage(hEditBox, WM_COPY, 0, 0);
        break;

    case IDM_PASTE:
        PostMessage(hEditBox, WM_PASTE, 0, 0);
        break;

    case IDM_DELETE:
        PostMessage(hEditBox, WM_CLEAR, 0, 0);
        break;
    }

    return 0;
}

// Handle File commands for the current trip.
// If the party has reached the valley, show the score before closing
// or replacing the trip. The menu stays active between modal dialogs.
long MainWindow::ProcessFileMenu(unsigned int menuItem, long lParam)
{
    switch (menuItem) {

    case IDM_NEWGAME:
        if (CheckScore())
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        else
            PostMessage(hWnd, OTM_NEW_JOURNEY, 0, 0);

        break;

    // Let the player finish the current trip before loading another.
    case IDM_LOADGAME:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else {
            if (appState == death_state ||
                appState == willvall_state ||
                appState == score_state)
                CheckLogSave();

            // A newly loaded game needs its own journal buffer.
            if (!NewGlobalLogBuf())
                return 0;
            if (LoadGame(hWnd)) {
                PostMessage(hWnd, OTM_SHOW_TRAIL, 0, 0);
            } else
                DeleteGlobalLogBuf();
        }

        break;

    case IDM_SAVEGAME:
        if (IsWindow(Main::hNonModalDlg))
            SendMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        if (SaveGame(hWnd))
            Main::newGameData = 0;
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
        break;

    case IDM_SAVELOG:
        if (IsWindow(Main::hNonModalDlg))
            SendMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        if (ExportLog(hWnd))
            Main::newLogData = 0;
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
        break;

    case IDM_CLOSE:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else if (CheckGameSave()) {
            CleanupChildren();
            PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
        }
        break;

    case IDM_EXIT:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else if (CheckGameSave()) {
            if (appState == death_state ||
                appState == willvall_state ||
                appState == score_state)
                CheckLogSave();

            DestroyWindow(hWnd);
        } else if (appState == death_state ||
                   appState == willvall_state ||
                   appState == score_state)
            CheckLogSave();

        break;
    }

    return 0;
}

// Sound and music toggles take effect directly. The other commands
// need a dialog procedure bound to this application instance.
// Release each procedure instance when its modal dialog returns.
long MainWindow::ProcessGameMenu(unsigned int menuItem, long lParam)
{
    DLGPROC dlgProcInstance;

    switch (menuItem) {
    case IDM_INTRODUCTION:
        dlgProcInstance = MakeProcInstance((FARPROC)IntroDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(203),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;

    case IDM_MUSIC:
        ToggleMusic();
        break;

    case IDM_SOUND:
        ToggleSound();
        break;

    case IDM_CLEARLIST:
        dlgProcInstance = MakeProcInstance((FARPROC)LegendDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_LEGENDS),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    // After the speed dialog closes, notify any open modeless dialog.
    case IDM_SIMULATION:
        dlgProcInstance = MakeProcInstance((FARPROC)SimSpeedDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_SIMSPEED),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_SIM_SPEED, 0, 0);
        break;

    case IDM_HUNT:
        dlgProcInstance = MakeProcInstance((FARPROC)HuntTimeDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_HUNTTIME),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    }

    return 0;
}

// Help contents always opens the index. Topic help follows the current
// game screen and Help on Help goes to the Windows reference.

long MainWindow::ProcessHelpMenu(unsigned int menuItem, long lParam)
{
    DLGPROC dlgProcInstance;

    switch (menuItem) {
    case IDM_HLPCONTENTS:
        WinHelp(hWnd, "oregon.hlp", HELP_INDEX, 0);
        break;
    case IDM_HLPSEARCH:
        CallHelp();
        break;

    case IDM_HLPHELP:
        WinHelp(hWnd, "winhelp.hlp", HELP_HELPONHELP, 0);
        break;

    case IDM_ABOUT:
        dlgProcInstance = MakeProcInstance((FARPROC)AboutDlgProc,
                                          Main::hInstance);

        // About belongs to the main window, even over a game dialog.

        DialogBox(Main::hInstance, MAKEINTRESOURCE(200),
                  hWnd, dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    }

    return 0;
}

#ifdef OTWIN_GROUPED
#include "wndreg.inl"
#endif

// File commands depend on the active screen. The last pass also checks
// the clipboard and selection before enabling commands in the journal.

void MainWindow::SetMenus(HMENU hMenu)
{
    if (!IsMenu(hMenu))
        return;

    // During the splash screen only the startup sequence can advance.
    switch (appState) {
    case no_state:
    case splash_state:
        // Wait for the timer to finish.
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // The title permits a new journey or a saved one.
    case title_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // The initial dialogs allow loading a trip until the player starts shopping.
    case welcome_state:
    case whoami_state:
    case startdate_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // Store and travel allow saving both the party and its journal.
    case store_state:
    case travel_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // Keep Exit disabled while the editor owns the current selection.
    case edit_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // During a timed sequence the player can save but cannot close or exit.
    case hunt_state:
    case raft_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // The valley summary precedes the score dialog.
    case willvall_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    default:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;
    }

    // Game and Help commands have different restrictions from File.
    switch (appState) {
    case no_state:
    case splash_state:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_GRAYED);

        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_GRAYED);
        break;

    case title_state:
    case welcome_state:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_ENABLED);
        break;

    // Once the trip has started, the introduction is unavailable.
    default:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_ENABLED);

        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_ENABLED);
        break;
    }

    // In the journal editor, the edit control and clipboard determine each command.
    if (appState == edit_state && IsWindow(hEditBox)) {
        if (SendMessage(hEditBox, EM_CANUNDO, 0, 0) != 0)
            EnableMenuItem(hMenu, IDM_UNDO, MF_ENABLED);
        else
            EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        if (SendMessage(hEditBox, EM_GETSEL, 0, 0) > 0) {
            EnableMenuItem(hMenu, IDM_CUT, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_COPY, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_ENABLED);
        } else {
            EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
        }
        if (IsClipboardFormatAvailable(CF_TEXT) != 0)
            EnableMenuItem(hMenu, IDM_PASTE, MF_ENABLED);
        else
            EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
    } else {
        EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
    }
}
