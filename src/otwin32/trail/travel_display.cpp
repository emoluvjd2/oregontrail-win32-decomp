// TRAVEL.CPP. Decide when to leave a stop and paint the trail or river scene.
#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "travel_settings.h"
#include "../constant.h"
#include "../app/main.h"
#include "../app/gendlg.h"
#include "../app/application_messages.h"
#include "../audio/playback.h"
#include "../audio/playback_state.h"
#include "../river/river.h"
#include "trail_display_windows.h"
#include "trail_map_composite.h"
#include "landmark.h"
#include "usergame.h"
#include "trail_event_dialog_runtime.h"

enum LandmarkType { scenic, river, fort };
const int kStartRafting = 100;

// Report only the first obstacle, checking oxen before the wheel, axle
// and tongue. An empty party also stops travel without a message.
int TravelClass::CheckContinue(HWND parent_window)
{
    int can_continue = 0;
    unsigned short flags = CUserGame::usergame->GetWagonCondition();

    // The low bit can stop the wagon even with an ox in the inventory.
    // Count the oxen to distinguish sickness from absence.
    if ((flags & needox) != 0 || CUserGame::usergame->GetOxen() <= 0) {
        if (CUserGame::usergame->GetOxen() <= 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NO_OXEN,
                "Can't Continue",
                can_continue);
        } else {
            OTMessageBox(
                parent_window,
                OT_TEXT_SICK_OX,
                "Can't Continue",
                can_continue);
        }
    } else {
        // The next three bits identify missing wagon parts. Test them in
        // repair order so only one request reaches the player at a time.
        if ((flags & needwheel) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_WHEEL,
                "Can't Continue",
                can_continue);
        } else if ((flags & needaxle) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_AXLE,
                "Can't Continue",
                can_continue);
        } else if ((flags & needtongue) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_TONGUE,
                "Can't Continue",
                can_continue);
        } else if (CUserGame::usergame->PeopleCount() > 0) {
            can_continue = 1;
        }
    }

    return can_continue;
}

// Checks whether trail progress has reached a stop state, marks the global
// landmark flag for normal progress stops, and notifies the parent window for
// river-stop route nodes.
int TravelClass::CheckLocation(
    HWND owner_window,
    int* stop_state)
{
    if (*stop_state <= 0) {
        if (CUserGame::usergame->GetWagonCondition() == 0 &&
            travelTics < travelTicsPerDay) {
            *stop_state = 0;
            atLandmark = 1;
        } else {
            *stop_state = 1;
        }

        {
            short route_node = CLandmark::landmark->landmarkID;
            if (route_node == columbia_river || route_node == barlow_toll_road) {
                PostMessageA(GetParent(owner_window), OTM_ARRIVE_IN_VALLEY, 0, 0);
            }
        }
    }

    return 0;
}

// Win32 checks the two callback addresses and ignores both results.
// The travel dialog owns the five objects deleted below.
void TravelClass::Cleanup()
{
    IsBadCodePtr((FARPROC)lpGBDlgProc);
    IsBadCodePtr((FARPROC)lpStatusDlgProc);

    delete riverCrossing;
    delete trailLog;
    delete landmarkDisplay;
    delete trottyOx;
    delete map;
}

// TRAVEL.CPP, lines 212-283.
int TravelClass::Continue(HWND hDlg)
{
    int canContinue, estMilesToNextLandmark, estMileMark;

    // With a wave device open at a stop, the non-CD path closes MIDI twice.
    if (atLandmark && SoundState::mci_playing) {
        CloseMCI();
        if (!Main::cdROMversion)
            CloseMidi();
    }
    if (!Main::cdROMversion)
        CloseMidi();

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);
    canContinue = CheckContinue(hDlg);

    if (atLandmark && (CUserGame::usergame->GetWagonCondition() & resting)) {
        RestAtLandmark(hDlg);
    } else {
        if (atLandmark && CLandmark::landmark->GetLandmarkType() == river &&
            !CUserGame::usergame->GetWagonCondition()) {
            InitRiverCrossing(hDlg);
        } else if (atLandmark && ContinueFromLandmark(hDlg) == kStartRafting) {
            return kStartRafting;
        }
    }

    if (!atLandmark && wagonState != rivercrossing && wagonState != setuprivercrossing)
        ContinueOnTrail(hDlg, canContinue, estMileMark);
    UpdateConditions(hDlg);
    return 0;
}

// TRAVEL.CPP, lines 289-318.
// Choose a branch at a fork. The Columbia River starts rafting and
// signals the change so the caller skips the normal overland departure.
int TravelClass::ContinueFromLandmark(HWND hDlg)
{
    int which;
    if (CLandmark::landmark->GetNextLandmark(1) > 0)
        which = GetRoute(hDlg);
    else
        which = 0;

    if (CLandmark::landmark->GetNextLandmark(which) == columbia_river) {
        PostMessage(GetParent(hDlg), OTM_START_RAFTING, 0, 0L);
        return kStartRafting;
    }
    if (!(CUserGame::usergame->GetWagonCondition() & resting)) {
        CUserGame::usergame->UpdateLandmark(which);
        atLandmark = 0;
        map->SetPath();
        trottyOx->SetLandmark(Main::hSuppInst, CLandmark::landmark->GetLittleBmpID());
    }
    return 0;
}

// TRAVEL.CPP, lines 324-373. Refresh the wagon and route marker even if
// the journey has to stop. Resume movement and its soundtrack only when
// the caller allows travel and the sound settings permit playback.
int TravelClass::ContinueOnTrail(HWND hDlg, int canContinue, int estMileMark)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (eventInProgress)
        trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                          timeOfDay, CurrentEvent::currentevent.eventID);
    else
        trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                          timeOfDay, 0);
    map->Display(hDlg, hDC, estMileMark);
    map->Update(hDlg, estMileMark);
    ReleaseDC(hDlg, hDC);

    if (canContinue) {
        simState = simmoving;
        wagonState = wagonmoving;
        SetButtons(hDlg, 1);
        if (Main::cdROMversion && Main::musicOn) {
            if (!SoundState::midi_playing) {
                CloseMidi();
                SetTunes(hDlg);
                if (!CUserGame::usergame->GetWagonCondition()) {
                    CloseMCI();
                    PlayMidi(0);
                }
            } else if (!CUserGame::usergame->GetWagonCondition()) {
                CloseMCI();
                PlayMidi(-1L);
            }
        } else if (!Main::cdROMversion && Main::musicOn)
            CloseMidi();
    } else {
        Stop(hDlg);
    }
    return 0;
}

// WaitAtRiver calls this on timer boundaries. This version leaves the palette alone.
void TravelClass::CycleColors()
{
}

void TravelClass::Display(HWND owner, HDC dc)
{
    RECT client_rect;
    int estMileMark;
    int estMilesToNextLandmark;

    GetClientRect(owner, &client_rect);
    HRGN clip_region = CreateRectRgn(
        client_rect.left,
        client_rect.top,
        client_rect.right,
        client_rect.bottom);
    SelectClipRgn(dc, clip_region);

    // Preserve the journal, moving scene and map while repainting the
    // surrounding dialog. Restore the full client clip for their own draws.
    ExcludeClipRect(
        dc,
        trailLog->rect.left + 3,
        trailLog->rect.top + 3,
        trailLog->rect.right - 3,
        trailLog->rect.bottom - 3);

    ExcludeClipRect(
        dc,
        trottyOx->rect.left,
        trottyOx->rect.top,
        trottyOx->rect.right,
        trottyOx->rect.bottom);

    ExcludeClipRect(
        dc,
        map->left,
        map->top,
        map->right,
        map->bottom);

    background.Display(dc, 0, 0);
    SelectClipRgn(dc, clip_region);
    DeleteObject(clip_region);

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);
    DisplayWeather(dc);
    DisplayTherm(
        dc);
    trailLog->Display(dc);

    if (wagonState == rivercrossing) {
        landmarkDisplay->Hide();
        riverCrossing->Display(
            dc,
            trailTics);
    } else if (atLandmark != 0) {
        landmarkDisplay->Display(
            owner,
            dc);
    } else {
        landmarkDisplay->Hide();
        map->Display(owner, dc, estMileMark);
        map->Update(owner, estMileMark);

        if (eventInProgress != 0) {
            const CurrentEvent& dialog =
                CurrentEvent::currentevent;
            trottyOx->Display(
                dc,
                trailTics,
                travelTics,
                travelTicsPerDay,
                timeOfDay,
                dialog.eventID);
        } else {
            trottyOx->Display(
                dc,
                trailTics,
                travelTics,
                travelTicsPerDay,
                timeOfDay,
                0);
        }
    }

    trailLog->ResetCaret();
}

// TRAVEL.CPP, lines 469-486.
// Show the landmark scene at a stop. On the trail, give the ox display
// an event ID only while that event is in progress.
void TravelClass::DisplayOxBoxCondition(HWND hDlg)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (atLandmark)
        landmarkDisplay->Display(hDlg, hDC);
    else {
        landmarkDisplay->Hide();
        if (eventInProgress)
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, CurrentEvent::currentevent.eventID);
        else
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, 0);
    }
    ReleaseDC(hDlg, hDC);
}
