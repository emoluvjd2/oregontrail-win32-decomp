// TRAVEL.CPP. Follow a branch and restore the map after a river crossing.
#include "../app/main.h"
#include "travel.h"
#include "../constant.h"
#include "usergame.h"
#include "landmark.h"
#include "../river/river.h"
#include "usermsg.h"
#include "trvbox.h"
#include "../app/gendlg.h"
#include "trail_event_dialog_runtime.h"
#include "trail_journal_state.h"
#include "trail_map_composite.h"

long __stdcall ChooseRouteDlgProc(
    HWND hDlg, unsigned int iMsg, unsigned int wParam, long lParam);

// The screen addresses the player. The journal tells the same event
// in the voice of the party or its leader.
enum { secondperson = 0, firstperson = 1 };

enum TrailMenuPosition {
    TrailMenuFile,
    TrailMenuEdit,
    TrailMenuGame,
    TrailMenuHelp
};

// TRAVEL.CPP, lines 1064-1079.
// Interpolate today's progress without changing the saved mileage.
// Stop both estimates at the next landmark.
void TravelClass::EstimateDistance(int *estMilesToNextLandmark, int *estMileMark)
{
    int milesTo = CUserGame::usergame->MilesToNextLandmark();
    if (milesTo < 0)
        milesTo = 0;
    *estMilesToNextLandmark = milesTo -
        CUserGame::usergame->GetMilesToday() * travelTics / travelTicsPerDay;
    if (*estMilesToNextLandmark < 0)
        *estMilesToNextLandmark = 0;
    *estMileMark = CUserGame::usergame->GetTotalMiles() + (milesTo - *estMilesToNextLandmark);
}

// Opens the route-divide choice dialog. The current route index selects which
// dialog template and default branch value are shown to the player.
int TravelClass::GetRoute(HWND owner_window)
{
    int route_choice;
    LPCSTR template_id;
    short route_id = CLandmark::landmark->GetNextLandmark(1);

    // Each template shows one fork. The dialog replaces its number with the choice.
    if (route_id == green_river) {
        route_choice = 1;
        template_id = MAKEINTRESOURCE(231);
    } else if (route_id == dalles) {
        route_choice = 2;
        template_id = MAKEINTRESOURCE(232);
    } else {
        route_choice = 3;
        template_id = MAKEINTRESOURCE(233);
    }

    ShowModalDialog(
        Main::hInstance,
        owner_window,
        (void*)ChooseRouteDlgProc,
        template_id,
        (long)&route_choice);

    return route_choice;
}

// Show the crossing report and add its journal version to the log.
// Restore the wagon, route map and menus after the animation ends.
void TravelClass::HandleRiverCrossingResults(
    HWND owner)
{
    int milesToLandmark;
    int mileMark;

    riverCrossing->Stop();

    wagonState = wagonmoving;
    SetButtons(owner, 1);

    OTMessageBox(
        owner,
        CUserMessage::usermessage.GetFinishedMessage(secondperson),
        "River Crossing",
        0);
    trailLog->AddEntry(
        CUserMessage::usermessage.GetFinishedMessage(firstperson));

    delete riverCrossing;
    riverCrossing = 0;

    EstimateDistance(&milesToLandmark, &mileMark);

    HDC dc = GetDC(owner);
    SelectPalette(dc, (HPALETTE)Main::hPal, 0);
    RealizePalette(dc);
    trottyOx->Display(
        dc,
        trailTics,
        travelTics,
        travelTicsPerDay,
        timeOfDay,
        CurrentEvent::currentevent.eventID);
    map->Display(owner, dc, mileMark);
    ReleaseDC(owner, dc);

    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuFile, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuEdit, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuGame, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuHelp, MF_BYPOSITION | MF_ENABLED);
    DrawMenuBar(GetParent(owner));
}
