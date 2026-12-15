#include "travel.h"
#include "travel_settings.h"
#include "trail_display_windows.h"
#include "usergame.h"
#include "../app/gendlg.h"
#include "../app/main.h"
// Open the Rest dialog and record the time spent in the trail log.
#include <stdlib.h>
#include <string.h>
#pragma intrinsic(strcpy, strcat)
#include "rest_dialog.h"

#include "trail_journal_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)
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
        MAKEINTRESOURCE(0xf2), (LPARAM)&rest_days);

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
            _itoa(rest_days, journal_text, 10);
            strcat(message, journal_text);
            strcat(message, " days.");
        } else {
            strcat(message, "a day.");
        }
        trailLog->AddEntry(message);
    }

    if (Main::musicOn && simState &&
        atLandmark && CUserGame::usergame->WagonCondition == 0) {
        landmarkDisplay->PlayTune(dialog);
    }
}
#pragma optimize("", on)
