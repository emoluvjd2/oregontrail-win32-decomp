#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "loadsave.h"
#include "application_runtime_lifecycle.h"
#include "save_game_confirmation.h"
#include "video_mode.h"

// Context help, save prompts and display checks for the main window.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Maps the current scene/controller mode to a WinHelp topic and dispatches it
// through the canonical help-file path.
long MainWindow::CallHelp()
{
    DWORD topic;
    int current_mode = appState;

    if (current_mode == kTitleState) {
        topic = 0x0401;
    } else if (current_mode == kWhoAmIState) {
        topic = 0x0402;
    } else if (current_mode == kTravelState) {
        topic = 0x0405;
    } else if (current_mode == kHuntState) {
        topic = 0x1003;
    } else if (current_mode == kRaftState) {
        topic = 1;
    } else if (current_mode == kEditState) {
        topic = 0x141c;
    } else {
        if (current_mode == kWillametteValleyState) {
            goto set_default_command;
        }

        topic = 1;
        if (current_mode == kScoreState) {
            goto send_message;
        }

set_default_command:
        topic = 1;
    }

send_message:
    return WinHelpA(
        hWnd,
        Main::helpFilePath,
        HELP_CONTEXT,
        topic);
}

// Yes opens the save dialog. Both Yes and No clear the pending flag,
// even if the player backs out of the save dialog. Cancel leaves it set.
int MainWindow::CheckGameSave()
{
    int finishExit = 1;

    if (appState == kTravelState &&
        Main::newGameData != 0) {
        int retval = DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_CHECK_SAVE_GAME),
            hWnd,
            (DLGPROC)CheckGameSaveDlgProc,
            0);

        if (retval == BTN_YES) {
            SaveGame(hWnd);
            Main::newGameData = 0;
        } else if (retval == BTN_NO) {
            Main::newGameData = 0;
        } else {
            finishExit = 0;
        }
    }

    return finishExit;
}

// Offers to export the pending trail journal before closing the current game.
int MainWindow::CheckLogSave()
{
    if (Main::newLogData != 0) {
        if (MessageBoxA(
                hWnd,
                OT_TEXT_SAVE_JOURNAL,
                "Game Over",
                MB_YESNO) == IDYES) {
            ExportLog(hWnd);
            Main::newLogData = 0;
            return 1;
        }

        Main::newLogData = 0;
        return 0;
    }

    return 0;
}

int MainWindow::CheckScore() const
{
    return appState == kWillametteValleyState;
}

// Probes the display DC for the indexed-color capabilities used by the game.
void MainWindow::CheckVideoMode()
{
    HDC tempDC;

    ScreenMode::video_256 = 1;
    tempDC = GetDC(hWnd);
    if (GetDeviceCaps(tempDC, BITSPIXEL) != ScreenMode::kBitsPerPixel ||
        (GetDeviceCaps(tempDC, RASTERCAPS) & RC_PALETTE) == 0) {
        ScreenMode::video_256 = 0;
    }
    ReleaseDC(hWnd, tempDC);
}

#pragma optimize("", on)
