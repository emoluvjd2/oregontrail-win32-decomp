// OREGON.CPP. Summarize the hunt and check whether it is safe to change screens.
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "main.h"
#include "application_runtime_lifecycle.h"
#include "save_game_confirmation.h"
#include "../hunt/hunt_outcome.h"
#include "../hunt/hunt_strings.h"
#include "../trail/usergame.h"
#include "../trail/usermsg.h"
#include "loadsave.h"
#include "video_mode.h"

// Choose the dialog and journal wording after the food update (0x00402fc0).
// The hunters can lose meat twice, first to the carrying limit and then
// to the wagon's food limit. In messages that show both weights, @S is
// the amount shot and @N is the amount that made it into the wagon.
void MainWindow::BuildHuntResultsMsg(
    HuntResultsInfo* outcome)
{
    char first_text[200];
    char second_text[200];
    unsigned int poundsShot = outcome->poundsShot;

    if (poundsShot == 0) {
        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(kNoMeatParty);
            return;
        }

        CUserMessage::usermessage.FillInMessage(kNoMeatAlone);
        return;
    }

    unsigned int poundsKept = outcome->poundsAccumulated;
    if (poundsKept == poundsShot) {
        memset(first_text, 0, sizeof(first_text));
        itoa(poundsKept, first_text, 10);
        int pounds_string_id =
            outcome->poundsAccumulated == 1 ? POUND : POUNDS;
        LoadStringA(
            Main::hInstance,
            pounds_string_id,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);
        CUserMessage::usermessage.FillInMessage(kAllMeatLoaded);
        return;
    }

    // The party left some behind, but everything carried back fit.
    if (outcome->poundsCarriedBack == poundsKept) {
        memset(first_text, 0, sizeof(first_text));
        itoa(poundsShot, first_text, 10);
        LoadStringA(
            Main::hInstance,
            POUNDS,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);

        memset(second_text, 0, sizeof(second_text));
        itoa(outcome->poundsAccumulated, second_text, 10);
        LoadStringA(
            Main::hInstance,
            POUNDS,
            second_text + strlen(second_text),
            sizeof(second_text) - strlen(second_text));
        CUserMessage::usermessage.SetEntity(second_text);

        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(kCarryLimitParty);
            return;
        }

        CUserMessage::usermessage.FillInMessage(kCarryLimitAlone);
        return;
    }

    // Only part of the load fit under the wagon's 2,000-pound food limit.
    if (poundsKept != 0) {
        memset(first_text, 0, sizeof(first_text));
        itoa(poundsShot, first_text, 10);
        LoadStringA(
            Main::hInstance,
            POUNDS,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);

        memset(second_text, 0, sizeof(second_text));
        poundsKept = outcome->poundsAccumulated;
        int pounds_string_id =
            poundsKept == 1 ? POUND : POUNDS;
        itoa(poundsKept, second_text, 10);
        LoadStringA(
            Main::hInstance,
            pounds_string_id,
            second_text + strlen(second_text),
            sizeof(second_text) - strlen(second_text));
        CUserMessage::usermessage.SetEntity(second_text);

        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(kSomeRoomParty);
            return;
        }

        CUserMessage::usermessage.FillInMessage(kSomeRoomAlone);
        return;
    }

    // The wagon was already full. Report only the original yield.
    memset(first_text, 0, sizeof(first_text));
    itoa(poundsShot, first_text, 10);
    LoadStringA(
        Main::hInstance,
        POUNDS,
        first_text + strlen(first_text),
        sizeof(first_text) - strlen(first_text));
    CUserMessage::usermessage.SetSupply(first_text);
    CUserMessage::usermessage.FillInMessage(kWagonFull);
}

// Open the WinHelp topic for the current screen. Topic 1 is the default.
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

// Cycling requires an eight-bit display with hardware palette support.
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

// Offer to save the journal when leaving the death or score screen.
// Keep the wait cursor until the next dialog is ready.
void MainWindow::CleanupChildren()
{
    int state = appState;

    if (state == kDeathState || state == kScoreState) {
        CheckLogSave();
    }

    Main::working = 1;
    SetCursor(LoadCursor(NULL, IDC_WAIT));

    if (IsWindow(Main::hNonModalDlg) != 0) {
        DestroyWindow(Main::hNonModalDlg);
        Main::hNonModalDlg = 0;
    }
}
