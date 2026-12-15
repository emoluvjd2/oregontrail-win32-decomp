#define WINVER 0x030a
// Use the Windows 3.1 API declarations shared with the Win16 implementation.

#include "../app/main.h"
#include "travel_class.h"
#include "../river/river.h"
#include "trail_event_text_access.h"
#include "trvbox.h"
#include "../app/gendlg.h"

#include "trail_event_dialog_runtime.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#pragma pack(push, 1)
#include "trail_journal_state.h"
#include "trail_map_composite.h"

#pragma pack(pop)

enum TrailMenuPosition {
    TrailMenuFile,
    TrailMenuEdit,
    TrailMenuGame,
    TrailMenuHelp
};

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Show the crossing report and add its journal version to the log.
// Restore the wagon, route map and menus after the animation ends.
void TravelClass::HandleRiverCrossingResults(
    HWND owner_window)
{
    int first_progress;
    int last_progress;

    riverCrossing->Stop();

    HWND owner = (HWND)owner_window;
    wagonState = wagonmoving;
    SetButtons(owner, 1);

    OTMessageBox(
        owner,
        GetEventText(CUserMessage::usermessage, kTrailEventPrompt),
        "River Crossing",
        0);
    trailLog->AddEntry(
        GetEventText(CUserMessage::usermessage, kTrailEventJournalEntry));

    delete riverCrossing;
    riverCrossing = 0;

    EstimateDistance(
            &first_progress,
            &last_progress);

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
    map->Display(
        owner,
        dc,
        last_progress);
    ReleaseDC(owner, dc);

    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuFile, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuEdit, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuGame, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(owner)), TrailMenuHelp, MF_BYPOSITION | MF_ENABLED);
    DrawMenuBar(GetParent(owner));
}

#pragma code_seg()
#pragma optimize("", on)
