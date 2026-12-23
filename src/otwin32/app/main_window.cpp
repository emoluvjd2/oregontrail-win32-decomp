// OREGON.CPP. Paint the main window and dispatch its menu commands.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <share.h>
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "application_runtime_lifecycle.h"
#include "loadsave.h"
#include "oregon.h"
#include "../trail/log.h"
#include "application_messages.h"

void DisplayIdent(HDC dc);

// Draw the four frame pieces on every repaint. While the splash is
// visible, draw it over the frame and restart its four-second timer.
void MainWindow::Paint()
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(hWnd, &paint);

    SelectPalette(dc, Main::hPal, 0);
    RealizePalette(dc);

    frame1.Display(dc);
    frame2.Display(dc);
    frame3.Display(dc);
    frame4.Display(dc);

    if (showSplash != 0) {
        splash->Display(dc);
        if (Main::cdROMversion == 0) {
            DisplayIdent(dc);
        }
        hTimer = SetTimer(hWnd, kSplashTimer, kSplashTimeout, 0);
    }

    EndPaint(hWnd, &paint);
}

#pragma pack(push, 1)
struct ident_struct {
    long product_number;
    short ident_flag, demo_flag, write_flag, server_flag, server_stat;
    short run_count, misc_flag, major_version, minor_version;
    char copyright[41], mecc_addr1[41], mecc_addr2[41], mecc_phone[41];
    char ident_string[41], member_number[41], user_name[41], product_name[41];
};

#pragma pack(pop)

// OREGON.CPP, lines 1576-1606. Display the owner recorded in PRODUCT.PF.
// When the identification flag is set, center the name on the splash screen.
void DisplayIdent(HDC dc)
{
    ident_struct ident;
    FILE* fp;
    char* licensed_name;
    HDC device_context;

    fp = _fsopen("product.pf", "rb", _SH_DENYWR);
    if (fp == 0) {
        FatalAppExitA(0, OT_TEXT_IDENT_OPEN);
    }

    if (fread(&ident, sizeof ident, 1, fp) == 0) {
        fclose(fp);
        FatalAppExitA(0, OT_TEXT_IDENT_READ);
    }
    fclose(fp);

    if (ident.ident_flag != 0) {
        licensed_name = ident.ident_string;
        if (strlen(licensed_name) == 0) {
            FatalAppExitA(0, OT_TEXT_IDENT_REQUIRED);
        }

        device_context = dc;
        SetTextColor(device_context, 0);
        SetTextAlign(device_context, TA_CENTER);
        SetBkMode(device_context, TRANSPARENT);
        // The second call passes a color where Windows expects a mode.
        // Both calls use SetBkMode in the shipped game.
        SetBkMode(device_context, RGB(255, 255, 255));
        TextOutA(
            device_context,
            320,
            315,
            "Licensed to:",
            12);
        TextOutA(
            device_context,
            320,
            340,
            licensed_name,
            strlen(licensed_name));
    }
}

// OREGON.CPP, lines 1610-1641.
// Post the requested editing command to the current edit control if its
// window still exists.
int MainWindow::ProcessEditMenu(
    unsigned int menuItem,
    unsigned int lParam)
{
    if (IsWindow(hEditBox) == 0) {
        return 0;
    }

    switch (LOWORD(menuItem)) {
    case IDM_UNDO:
        PostMessageA(hEditBox, EM_UNDO, 0, 0);
        return 0;

    case IDM_CUT:
        PostMessageA(hEditBox, WM_CUT, 0, 0);
        return 0;

    case IDM_COPY:
        PostMessageA(hEditBox, WM_COPY, 0, 0);
        return 0;

    case IDM_PASTE:
        PostMessageA(hEditBox, WM_PASTE, 0, 0);
        return 0;

    case IDM_DELETE:
        PostMessageA(hEditBox, WM_CLEAR, 0, 0);
        break;
    }

    return 0;
}

// OREGON.CPP, lines 1646-1725. WM_COMMAND supplies the File menu ID in
// the low word of menuItem. The control handle in lParam is unused.
// At Willamette Valley, New, Load, Close and Exit queue the score screen
// and return immediately. The original command is not queued again.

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

// OREGON.CPP, lines 1730-1821.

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
            MAKEINTRESOURCE(DLG_INTRODUCTION),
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
            MAKEINTRESOURCE(DLG_ABOUT),
            hWnd,
            (DLGPROC)AboutDlgProc,
            0);
        break;
    }

    return 0;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT iMessage, WPARAM wParam, LPARAM lParam);

// Choose the edition's icon and reserve space in each window for the
// object pointer that WndProc stores during creation.
void MainWindow::Register()
{
    WNDCLASSA wndclass;
    HINSTANCE instance = Main::hInstance;

    wndclass.style = CS_BYTEALIGNWINDOW;
    wndclass.lpfnWndProc = WndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = sizeof(Window*);
    wndclass.hInstance = instance;

    if (Main::cdROMversion != 0) {
        wndclass.hIcon = LoadIconA(instance, MAKEINTRESOURCE(OTCD_ICON));
    } else {
        wndclass.hIcon = LoadIconA(instance, MAKEINTRESOURCE(OTWIN_ICON));
    }

    wndclass.hCursor = LoadCursor(NULL, IDC_ARROW);
    wndclass.hbrBackground = 0;
    wndclass.lpszMenuName = "MAINMENU";
    wndclass.lpszClassName = szClassName;

    if (RegisterClassA(&wndclass) == 0) {
        FatalAppExitA(0, OT_TEXT_WINDOW_CLASS);
    }
}

// OREGON.CPP, lines 1851-2016. Update the registered menu when it opens.
// File commands depend on the current screen. Editing also checks the clipboard.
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
