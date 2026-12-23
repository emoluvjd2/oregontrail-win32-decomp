// TRAVEL.CPP. Travel commands and dialog transitions.
#define WIN32_LEAN_AND_MEAN
#include <stdlib.h>
#include <string.h>
#include "travel.h"
#include "travel_settings.h"
#include "trvdlg.h"
#include "rest_dialog.h"
#include "../constant.h"
#include "../audio/playback_state.h"
#include "../audio/playback.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "landmark.h"
#include "../app/main.h"
#include "../app/gendlg.h"
#include "trail_journal_state.h"
#include "usermsg.h"
#include "../app/application_messages.h"

BOOL CALLBACK DropDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK ChangePaceDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK ChangeRationsDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
int __stdcall GuideDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
int __stdcall PartyStatusDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
int __stdcall TalkDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);
long __stdcall TradeDlgProc(HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

// A canceled drop leaves di.item at -1. Otherwise write the quantity and
// supply name to the journal using the party's voice, then refresh the view.
void TravelClass::DoDrop(HWND hDlg)
{
    DropInfo di;
    char numStr[10];
    char supply[40];
    char text[100];

    di.item = kNoDrop;
    di.qty = 0;
    ShowModalDialog(Main::hInstance, hDlg, (void*)DropDlgProc, MAKEINTRESOURCE(kDropDialog), (long)&di);

    // The dialog has already adjusted the inventory. Its item and
    // quantity describe the journal entry to write here.
    if (di.HasSelection()) {
        memset(text, 0, sizeof(text));
        memset(numStr, 0, sizeof(numStr));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(text, OT_TEXT_PARTY_DROP);
        } else {
            strcpy(text, OT_TEXT_SOLO_DROP);
        }

        itoa((int)di.qty, numStr, 10);
        strcat(text, numStr);
        strcat(text, " ");

        // String 500 is for oxen. The six choices use 501 through 506.
        LoadString(Main::hInstance, 500 + di.item, supply, sizeof supply - 1);
        strlwr(supply);

        // Labels for wagon parts lose their final plural letter. Clothes,
        // ammunition and food need a singular unit as well.
        if (di.qty == 1) {
            if (di.item == bullet) {
                strcpy(supply, OT_TEXT_AMMO_UNIT);
            } else if (di.item == clothes) {
                strcpy(supply, OT_TEXT_CLOTHING_UNIT);
            } else if (di.item == food) {
                strcpy(supply, OT_TEXT_FOOD_UNIT);
            } else {
                supply[strlen(supply) - 1] = '\0';
            }
        }

        strncat(text, supply, sizeof text - strlen(text) - 2);
        strcat(text, ".");

        trailLog->AddEntry(text);
        UpdateConditions(hDlg);
    }

    // The modal dialog can interrupt the landmark music even on Cancel.
    // Check whether the wagon is still stopped there before restarting.
    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(hDlg);
    }
}

// Opens the guidebook dialog and resumes route audio when travel is still
// active behind the modal dialog.
void TravelClass::DoGuideBook(
    HWND owner,
    long guide_page)
{
    ShowModalDialog(
        Main::hSuppInst,
        owner,
        (void*)GuideDlgProc,
        MAKEINTRESOURCE(kGuideDialog),
        guide_page);

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner);
    }
}

// Record a change of pace in the journal and select its music on CD.
void TravelClass::DoPace(HWND owner_window)
{
    short old_pace = CUserGame::usergame->GetPace();
    // The original action reads a short even though the modal dialog writes an int.
    short selected_pace;
    char pace_text[25];
    char diary_message[100];

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChangePaceDlgProc,
        MAKEINTRESOURCE(kPaceDialog),
        (LPARAM)&selected_pace);

    if (-1 < selected_pace) {
        ChangePace(
            owner_window,
            CUserGame::usergame->GetPace(),
            selected_pace);
        CUserGame::usergame->SetPace(selected_pace);
    }

    if (CUserGame::usergame->GetPace() != old_pace) {
        memset(diary_message, 0, sizeof(diary_message));
        memset(pace_text, 0, sizeof(pace_text));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(diary_message, OT_TEXT_PARTY_PACE);
        } else {
            strcpy(diary_message, OT_TEXT_SOLO_PACE);
        }

        LoadStringA(
            Main::hInstance,
            IDS_PACE + CUserGame::usergame->GetPace(),
            pace_text,
            sizeof pace_text - 1);
        strlwr(pace_text);
        strcat(pace_text, " pace.");

        if (CUserGame::usergame->GetPace() != steady) {
            if (old_pace < CUserGame::usergame->GetPace()) {
                strcat(diary_message, "more ");
            } else {
                strcat(diary_message, "less ");
            }
        }

        strcat(diary_message, pace_text);
        trailLog->AddEntry(diary_message);

        if (Main::cdROMversion != 0) {
            if (Main::musicOn == 0) {
                return;
            }

            CloseMidi();
            SetTunes(owner_window);
        }
    }

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner_window);
    }
}

// Use the same ration names in the journal and the status panel.
void TravelClass::DoRations(HWND owner_window)
{
    int old_rations = CUserGame::usergame->GetRations();
    // The original action reads a short even though the modal dialog writes an int.
    short selected_rations;
    char ration_text[25];
    char diary_message[100];

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChangeRationsDlgProc,
        MAKEINTRESOURCE(kRationsDialog),
        (LPARAM)&selected_rations);

    if (-1 < selected_rations) {
        ChangeRations(
            owner_window,
            CUserGame::usergame->GetRations(),
            selected_rations);
        CUserGame::usergame->SetRations(selected_rations);
    }

    if (CUserGame::usergame->GetRations() != old_rations) {
        memset(diary_message, 0, sizeof(diary_message));
        memset(ration_text, 0, sizeof(ration_text));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(diary_message, OT_TEXT_PARTY_RATIONS);
        } else {
            strcpy(diary_message, OT_TEXT_SOLO_RATIONS);
        }

        LoadStringA(
            Main::hInstance,
            IDS_RATIONS + CUserGame::usergame->GetRations(),
            ration_text,
            sizeof ration_text - 1);
        strlwr(ration_text);
        strcat(diary_message, ration_text);
        strcat(diary_message, " portions.");

        trailLog->AddEntry(diary_message);
    }

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner_window);
    }
}

// Charge any miles already traveled before starting a rest.
void TravelClass::DoRest(HWND dialog)
{
    // The modal dialog writes this output on OK and Cancel. The original
    // assumes success. A failed dialog can leave rest_days unset.
    int rest_days;

    // Keep the original journal layout. Four digits put the terminator at
    // the first character of the sentence, so only three digits fit intact.
    enum { kNumberSpace = 4, kMessageSpace = 50 };
    char journal_text[kNumberSpace + kMessageSpace];

    ShowModalDialog(
        Main::hInstance, dialog, (void*)RestDlgProc,
        MAKEINTRESOURCE(kRestDialog), (LPARAM)&rest_days);

    if (rest_days > 0) {
        CUserGame::usergame->UpdateMiles(
            travelTics * 100 / travelTicsPerDay);
        if (travelTics > 1) {
            CUserGame::usergame->DowngradeWagonCondition(resting, static_cast<short>(rest_days + 1));
        } else {
            CUserGame::usergame->DowngradeWagonCondition(resting, static_cast<short>(rest_days));
        }
        travelTics = 1;
        Continue(dialog);

        char* message = journal_text + kNumberSpace;
        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(message, OT_TEXT_PARTY_REST);
        } else {
            strcpy(message, OT_TEXT_SOLO_REST);
        }
        if (rest_days > 1) {
            itoa(rest_days, journal_text, 10);
            strcat(message, journal_text);
            strcat(message, " days.");
        } else {
            strcat(message, "a day.");
        }
        trailLog->AddEntry(message);
    }

    if (Main::musicOn && simState != simmoving &&
        atLandmark && CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(dialog);
    }
}

// Open the modeless status dialog. Restore the callback if its address is stale.
void TravelClass::DoStatus(HWND owner)
{
    if (IsBadCodePtr((FARPROC)lpStatusDlgProc) != 0) {
        lpStatusDlgProc = (DLGPROC)PartyStatusDlgProc;
    }

    CreateDialogParamA(
        Main::hInstance,
        MAKEINTRESOURCE(kPartyStatusDialog),
        owner,
        lpStatusDlgProc,
        0);

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner);
    }
}

// Opens one of the cycling talk/info dialogs and advances the cycling index.
void TravelClass::DoTalk(HWND owner)
{
    ShowModalDialog(
        Main::hSuppInst,
        owner,
        (void*)TalkDlgProc,
        MAKEINTRESOURCE(kTalkDialog),
        curTalker);

    curTalker = (curTalker + 1) % TalkersPerLandmark;

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner);
    }
}

// Runs the trade-selection dialog and refreshes trail state if a trade was
// accepted.
void TravelClass::DoTrade(HWND owner)
{
    int accepted;

    ShowModalDialog(
        Main::hInstance,
        owner,
        (void*)TradeDlgProc,
        MAKEINTRESOURCE(kTradeDialog),
        (long)&accepted);

    if (accepted != 0) {
        trailLog->AddEntry(CUserMessage::usermessage.GetFinishedMessage(1));
        UpdateConditions(owner);
    }

    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->GetWagonCondition() == 0) {
        landmarkDisplay->PlayTune(owner);
    }
}
