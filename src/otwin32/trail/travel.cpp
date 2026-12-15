// TRAVEL.CPP. Update the travel display and advance the trail clock.
#define WIN32_LEAN_AND_MEAN
#include "travel_class.h"
#include "travel_settings.h"
#include "../constant.h"
#include "../audio/playback_state.h"
#include "trail_display_windows.h"
#include "trvbox.h"
#include "../app/main.h"
#include "../app/application_messages.h"
#include "trail_map_composite.h"
#include "../audio/playback.h"
#include "landmark.h"
#include "usergame.h"
#include "eventapi.h"
#include "trail_event_dialog_runtime.h"

typedef SoundState Playback;

// LANDMARK.H distinguishes the type of stop from its index on the route.
const int scenic = 0, river = 1, fort = 2;

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "travel_continue.inl"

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

#include "travel_oxbox.inl"
#include "travel_distance.inl"
#include "travel_resume.inl"
#include "travel_update.inl"
#include "travel_day.inl"

// TRAVEL.CPP, lines 1798-1815. The first half of the night can trigger
// an event. At dawn, credit the completed fraction of the travel day and
// restart the clock before refreshing the wagon display.
int TravelClass::UpdateHalfNight(HWND hDlg)
{
    if (trailTics % ticsPerHalfNight == 0) {
        ++timeOfDay;
        if (timeOfDay == night) {
            GenerateRandomEvents(hDlg, timeOfDay);
        } else if (timeOfDay > night) {
            CUserGame::usergame->ANewDay(travelTics * 100 / travelTicsPerDay);
            timeOfDay = earlyAM;
            GenerateRandomEvents(hDlg, earlyAM);
            travelTics = 1;
            tics = 1;
            DisplayOxBoxCondition(hDlg);
        }
        trailTics = 1;
        UpdateConditions(hDlg);
    }
    return 0;
}

#include "travel_clock.inl"

// TRAVEL.CPP, lines 1880-1914. While the wagon waits, a single timer
// interval runs the midday and night events and starts the next day.
int TravelClass::UpdateWaitDay(HWND hDlg)
{
    if (trailTics % ticsPerWaitDay == 0) {
        GenerateRandomEvents(hDlg, midday);
        GenerateRandomEvents(hDlg, night);
        CUserGame::usergame->ANewDay(travelTics * 100 / travelTicsPerDay);
        GenerateRandomEvents(hDlg, earlyAM);

        landmarkDisplay->Set(CLandmark::landmark->GetSceneID(), CLandmark::landmark->GetName(), 1);
        DisplayOxBoxCondition(hDlg);
        timeOfDay = tics = travelTics = trailTics = 1;
        if (!CUserGame::usergame->GetWagonCondition()) {
            if (atLandmark) {
                eventInProgress = 0;
                Stop(hDlg);
            } else if (Main::cdROMversion && Main::musicOn) {
                if (SoundState::midi_playing)
                    PlayMidi(-1L);
                else {
                    CloseMCI();
                    PlayMidi(0);
                }
            }
        }
        UpdateConditions(hDlg);
    }
    return 0;
}

#pragma optimize("", on)
