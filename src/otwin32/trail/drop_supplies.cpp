#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "../app/gendlg.h"
#include "../app/main.h"

#include "accepted_semantic_dependencies.h"

#include <stdlib.h>
#include <string.h>
#include "trail_journal_state.h"
#include "trvdlg.h"

BOOL CALLBACK DropDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

// A canceled drop leaves di.item at -1. Otherwise write the quantity and
// supply name to the journal using the party's voice, then refresh the view.
void TravelClass::DoDrop(HWND hDlg)
{
    DropInfo di;
    char numStr[10];
    char supply[40];
    char text[100];

    di.item = -1;
    di.qty = 0;
    ShowModalDialog(Main::hInstance, hDlg, (void*)DropDlgProc, MAKEINTRESOURCE(0xf0), (long)&di);

    // The dialog has already adjusted the inventory. Its item and
    // quantity describe the journal entry to write here.
    if (di.item != -1) {
        memset(text, 0, sizeof(text));
        memset(numStr, 0, sizeof(numStr));

        if (CUserGame::usergame->PeopleCount() > 1) {
            strcpy(text, OT_TEXT_PARTY_DROP);
        } else {
            strcpy(text, OT_TEXT_SOLO_DROP);
        }

        _itoa((int)di.qty, numStr, 10);
        strcat(text, numStr);
        strcat(text, " ");

        LoadStringA(
            Main::hInstance,
            (unsigned int)((int)di.item + 500),
            supply,
            0x27);
        _strlwr(supply);

        // Labels for wagon parts lose their final plural letter. Clothes,
        // ammunition and food need a singular unit as well.
        if (di.qty == 1) {
            if (di.item == 2) {
                strcpy(supply, OT_TEXT_AMMO_UNIT);
            } else if (di.item == 1) {
                strcpy(supply, OT_TEXT_CLOTHING_UNIT);
            } else if (di.item == 6) {
                strcpy(supply, OT_TEXT_FOOD_UNIT);
            } else {
                supply[strlen(supply) - 1] = '\0';
            }
        }

        strncat(text, supply, 0x62 - strlen(text));
        strcat(text, ".");

        trailLog->AddEntry(text);
        UpdateConditions(hDlg);
    }

    // The modal dialog can interrupt the landmark music even on Cancel.
    // Check whether the wagon is still stopped there before restarting.
    if (Main::musicOn != 0 &&
        simState != simmoving &&
        atLandmark != 0 &&
        CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay->PlayTune(hDlg);
    }
}
