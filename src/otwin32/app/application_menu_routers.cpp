#include "main.h"
#include "oregon.h"
#include "application_messages.h"
#include "application_runtime_lifecycle.h"

// OREGON.CPP, lines 1730-1821 and 1851-2016.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <windows.h>

BOOL CALLBACK SimSpeedDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK HuntTimeDlgProc(HWND, UINT, WPARAM, LPARAM);
long __stdcall IntroDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
BOOL CALLBACK LegendDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL __stdcall AboutDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

// Route game settings and dialogs. After the speed dialog closes, notify
// the current modeless window even if the player canceled.
int MainWindow::ProcessGameMenu(
    unsigned int menuItem,
    long lParam)
{
    switch (LOWORD(menuItem)) {
    case IDM_INTRODUCTION:
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(203),
            hWnd,
            (DLGPROC)IntroDlgProc,
            0);
        return 0;

    case IDM_MUSIC:
        ToggleMusic();
        return 0;

    case IDM_SOUND:
        ToggleSound();
        return 0;

    case IDM_CLEARLIST:
        // The score editor decides which entries to remove. Opening it
        // leaves the saved list intact until the player confirms.
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_LEGENDS),
            hWnd,
            (DLGPROC)LegendDlgProc,
            0);
        return 0;

    case IDM_SIMULATION:
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_SIMSPEED),
            hWnd,
            (DLGPROC)SimSpeedDlgProc,
            0);
        // The modal dialog returns zero on Cancel. This notification still
        // asks the active screen to use the current speed.
        if (IsWindow(Main::hNonModalDlg) != 0) {
            PostMessageA(
                Main::hNonModalDlg,
                OTM_SIM_SPEED,
                0,
                0);
            return 0;
        }
        break;

    case IDM_HUNT:
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_HUNTTIME),
            hWnd,
            (DLGPROC)HuntTimeDlgProc,
            0);
    }

    return 0;
}

// Route the help commands to WinHelp or open the game's About dialog.
int MainWindow::ProcessHelpMenu(
    unsigned int menuItem,
    long lParam)
{
    switch (LOWORD(menuItem)) {
    case IDM_HLPCONTENTS:
        WinHelpA(hWnd, Main::helpFilePath, HELP_INDEX, 0);
        return 0;

    case IDM_HLPSEARCH:
        CallHelp();
        return 0;

    case IDM_HLPHELP:
        WinHelpA(hWnd, "winhelp.hlp", HELP_HELPONHELP, 0);
        return 0;

    case IDM_ABOUT:
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(200),
            hWnd,
            (DLGPROC)AboutDlgProc,
            0);
        break;
    }

    return 0;
}

void MainWindow::SetMenus(HMENU hMenu)
{
    if (IsMenu(hMenu) == 0) {
        return;
    }

    switch (appState) {
    case kNoState:
    case kSplashState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    case kTitleState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    case kWelcomeState:
    case kWhoAmIState:
    case kStartDateState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    case kStoreState:
    case kTravelState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    case kHuntState:
    case kRaftState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    case kEditState:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    case kWillametteValleyState:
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

    switch (appState) {
    case kNoState:
    case kSplashState:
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

    case kTitleState:
    case kWelcomeState:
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
    if (appState == kEditState && IsWindow(hEditBox)) {
        if (SendMessageA(hEditBox, EM_CANUNDO, 0, 0) != 0) {
            EnableMenuItem(hMenu, IDM_UNDO, MF_ENABLED);
        } else {
            EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        }
        if (SendMessageA(hEditBox, EM_GETSEL, 0, 0) > 0) {
            EnableMenuItem(hMenu, IDM_CUT, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_COPY, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_ENABLED);
        } else {
            EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
        }
        if (IsClipboardFormatAvailable(CF_TEXT) != 0) {
            EnableMenuItem(hMenu, IDM_PASTE, MF_ENABLED);
        } else {
            EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
        }
    } else {
        EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
    }
}
