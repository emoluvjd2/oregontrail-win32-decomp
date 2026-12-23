// TRAVEL.CPP. Update the travel display and advance the trail clock.
#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include <mmsystem.h>
#include <string.h>
#include <stdlib.h>
#include "travel_settings.h"
#include "../constant.h"
#include "../audio/playback_state.h"
#include "trail_display_windows.h"
#include "../app/main.h"
#include "../app/application_messages.h"
#include "trail_map_composite.h"
#include "../audio/playback.h"
#include "landmark.h"
#include "usergame.h"
#include "eventapi.h"

// LANDMARK.H distinguishes the type of stop from its index on the route.
enum LandmarkType { scenic, river, fort };

// TRAVEL.CPP, lines 1421-1431.
// Count travel time only between stops, with a clear wagon condition
// and time left in the day's journey.
int TravelClass::OnTheTrail()
{
    if (atLandmark == 0 &&
        CUserGame::usergame->GetWagonCondition() == 0 &&
        wagonState != rivercrossing &&
        simState != simstopped &&
        travelTics < travelTicsPerDay)
        return 1;
    else
        return 0;
}

// Continue takes this path when the party is resting at a landmark.
// Restart the simulation without changing the wagon's resting condition.
int TravelClass::RestAtLandmark(HWND owner_window)
{
    simState = simmoving;
    SetButtons(owner_window, 1);
    return 0;
}

// TRAVEL.CPP, lines 1447-1457.
void TravelClass::Resume(HWND hDlg)
{
    if (atLandmark && Main::musicOn && simState != simmoving &&
        !CUserGame::usergame->GetWagonCondition()) {
        if ((Main::cdROMversion && !SoundState::mci_playing) ||
            (!Main::cdROMversion && !SoundState::midi_playing))
            landmarkDisplay->PlayTune(hDlg);
    }
}

// River setup and the crossing itself disable the ordinary trail actions.
// Each group updates only the button for the current ration or pace.
// EnableButton ignores repaint and calls EnableWindow only on a change.

void TravelClass::SetButtons(
    void* owner_window,
    int repaint)
{
    if (wagonState != rivercrossing && wagonState != setuprivercrossing) {
        EnableButton(GetDlgItem(owner_window, ID_DROP), 1, repaint);
        EnableButton(GetDlgItem(owner_window, ID_STATUS), 1, repaint);
        EnableButton(GetDlgItem(owner_window, ID_GUIDE), 1, repaint);

        if (CUserGame::usergame->GetRations() == filling) {
            EnableButton(GetDlgItem(owner_window, ID_FILLING), 1, repaint);
        } else if (CUserGame::usergame->GetRations() == meager) {
            EnableButton(GetDlgItem(owner_window, ID_MEAGER), 1, repaint);
        } else {
            EnableButton(GetDlgItem(owner_window, ID_BARE_BONES), 1, repaint);
        }

        EnableButton(GetDlgItem(owner_window, ID_TALK), 1, repaint);
        EnableButton(GetDlgItem(owner_window, ID_TRADE), 1, repaint);
        EnableButton(GetDlgItem(owner_window, ID_REST), 1, repaint);

        if (CUserGame::usergame->GetPace() == steady) {
            EnableButton(GetDlgItem(owner_window, ID_STEADY), 1, repaint);
        } else if (CUserGame::usergame->GetPace() == strenuous) {
            EnableButton(GetDlgItem(owner_window, ID_STRENUOUS), 1, repaint);
        } else {
            EnableButton(GetDlgItem(owner_window, ID_GRUELING), 1, repaint);
        }
    } else {
        EnableButton(GetDlgItem(owner_window, ID_DROP), 0, repaint);
        EnableButton(GetDlgItem(owner_window, ID_STATUS), 0, repaint);
        EnableButton(GetDlgItem(owner_window, ID_GUIDE), 0, repaint);

        if (CUserGame::usergame->GetRations() == filling) {
            EnableButton(GetDlgItem(owner_window, ID_FILLING), 0, repaint);
        } else if (CUserGame::usergame->GetRations() == meager) {
            EnableButton(GetDlgItem(owner_window, ID_MEAGER), 0, repaint);
        } else {
            EnableButton(GetDlgItem(owner_window, ID_BARE_BONES), 0, repaint);
        }

        EnableButton(GetDlgItem(owner_window, ID_TALK), 0, repaint);
        EnableButton(GetDlgItem(owner_window, ID_TRADE), 0, repaint);
        EnableButton(GetDlgItem(owner_window, ID_REST), 0, repaint);

        if (CUserGame::usergame->GetPace() == steady) {
            EnableButton(GetDlgItem(owner_window, ID_STEADY), 0, repaint);
        } else if (CUserGame::usergame->GetPace() == strenuous) {
            EnableButton(GetDlgItem(owner_window, ID_STRENUOUS), 0, repaint);
        } else {
            EnableButton(GetDlgItem(owner_window, ID_GRUELING), 0, repaint);
        }
    }

    if (wagonState != rivercrossing && wagonState != setuprivercrossing) {
        EnableButton(GetDlgItem(owner_window, ID_HUNT), 1, repaint);
    } else {
        EnableButton(GetDlgItem(owner_window, ID_HUNT), 0, repaint);
    }

    // Store has its own rule. The party must be stopped or suspended
    // at a fort (type 2) or at Independence (route index 0).
    if ((simState == simstopped || simState == simsuspended) &&
        atLandmark != 0 &&
        (CLandmark::landmark->GetLandmarkType() == fort ||
         CUserGame::usergame->GetNextLandmark() == independence)) {
        EnableButton(GetDlgItem(owner_window, ID_STORE), 1, repaint);
    } else {
        EnableButton(GetDlgItem(owner_window, ID_STORE), 0, repaint);
    }

    // Outside a crossing, only an explicit stop enables Continue.
    // Suspended travel keeps Time Out enabled just as moving travel does.
    if (wagonState != setuprivercrossing && wagonState != rivercrossing) {
        if (simState == simstopped) {
            EnableButton(GetDlgItem(owner_window, ID_CONTINUE), 1, repaint);
            EnableButton(GetDlgItem(owner_window, ID_TIMEOUT), 0, repaint);
        } else {
            EnableButton(GetDlgItem(owner_window, ID_CONTINUE), 0, repaint);
            EnableButton(GetDlgItem(owner_window, ID_TIMEOUT), 1, repaint);
        }
    } else {
        EnableButton(GetDlgItem(owner_window, ID_CONTINUE), 0, repaint);
        EnableButton(GetDlgItem(owner_window, ID_TIMEOUT), 0, repaint);
    }
}

// TRAVEL.CPP. SetTunes (Win16 26:31d6). On CD, open the MIDI file for
// the current pace. The caller decides when playback starts.
void TravelClass::SetTunes(HWND hDlg)
{
    if (Main::cdROMversion) {
        short pace = CUserGame::usergame->GetPace();
        if (pace == steady) {
            OpenMidi(hDlg, "steady.mid");
        } else if (pace == strenuous) {
            OpenMidi(hDlg, "stren.mid");
        } else {
            OpenMidi(hDlg, "grueling.mid");
        }
    }
}

// Stop the music and refresh the controls once per stop.
void TravelClass::Stop(HWND owner)
{
    if (simState != simstopped) {
        simState = simstopped;
        SetButtons(owner, 1);

        if (SoundState::midi_playing != 0) {
            StopMidi();
        }

        if (Main::cdROMversion != 0) {
            CloseMCI();
        } else if (SoundState::midi_playing != 0) {
            CloseMidi();
        }

        UpdateConditions(owner);
    }
}

// Preserve an explicit stop. Otherwise suspend travel while a dialog is
// open. The CD version calls StopMidi even if travel was already stopped.
void TravelClass::Suspend(HWND)
{
    if (simState != simstopped) {
        simState = simsuspended;
    }

    if (Main::cdROMversion != 0) {
        StopMidi();
    }
}

// TRAVEL.CPP, lines 1604-1660.
// Advance the current activity before charging time to the wagon.
// The trail clock ticks even while the wagon waits or crosses a river.
void TravelClass::Update(HWND hDlg)
{
    int estMilesToNextLandmark;
    int estMileMark;

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    if (atLandmark == 0 &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        travelTics < travelTicsPerDay) {
        CheckLocation(hDlg, &estMilesToNextLandmark);
    }

    if (atLandmark && wagonState != rivercrossing &&
        wagonState != setuprivercrossing && !CUserGame::usergame->GetWagonCondition() &&
        travelTics < travelTicsPerDay) {
        if (CLandmark::landmark->GetLandmarkID() != barlow_toll_road)
            ArrivedAtLandmark(hDlg);
    } else {
        if (wagonState == rivercrossing) {
            UpdateRiverCrossing(hDlg);
        } else {
            if ((CUserGame::usergame->GetWagonCondition() & resting) ||
                (CUserGame::usergame->GetWagonCondition() & delayed)) {
                UpdateWaitDay(hDlg);
            } else {
                if (timeOfDay < 2)
                    UpdateHalfDay(hDlg);
                else
                    UpdateHalfNight(hDlg);
            }
        }
    }

    if (OnTheTrail() != 0) {
        if (++travelTics >= travelTicsPerDay) {
            UpdateConditions(hDlg);
        }
    }

    ++trailTics;

    if (OnTheTrail() != 0 &&
        ticsPerMile > 0) {
        map->Update(hDlg, estMileMark);
    }
}

// Refresh the conditions panel and the text fields beside the map.
//
// Compare each new caption with its current window text before
// asking Windows to redraw it. The two graphics are drawn directly
// into the dialog. An open party status window gets a separate
// notification after the fields are current.
void TravelClass::UpdateConditions(HWND hDlg)
{
    char text[40];
    char oldText[40];

    // The simulated date changes at the start of a new day.
    strncpy(text, CUserGame::usergame->SimTime.GetDate(), sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_DATE), oldText, sizeof oldText - 1);
    if (strcmp(text, oldText))
        SetWindowText(GetDlgItem(hDlg, ID_DATE),
                      CUserGame::usergame->SimTime.GetDate());

    // Both images use the game palette.
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    DisplayTherm(hDC);
    DisplayWeather(hDC);
    ReleaseDC(hDlg, hDC);

    // The destination caption starts with the word To.
    int miles;
    memset(text, 0, sizeof text);
    strcpy(text, "To ");
    LoadString(Main::hSuppInst, CLandmark::landmark->GetShortName(),
               text + 3, sizeof text - 5);
    strcat(text, ":");
    GetWindowText(GetDlgItem(hDlg, ID_DESTINATION), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_DESTINATION), text);
    memset(text, 0, sizeof text);
    miles = CUserGame::usergame->MilesToNextLandmark();
    if (miles < 0)
        miles = 0;
    itoa(miles, text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_MILES_TO_GO), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_MILES_TO_GO), text);

    // The total reflects the mileage already credited to the journey.
    memset(text, 0, sizeof text);
    itoa(CUserGame::usergame->GetTotalMiles(), text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_MILES_TRAVELED), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_MILES_TRAVELED), text);

    // Count both stored food and perishables.
    memset(text, 0, sizeof text);
    itoa(CUserGame::usergame->GetFood() + CUserGame::usergame->GetPerishableFood(), text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_FOOD), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_FOOD), text);

    // Every 35 health points advance the group to the next description.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_GROUP_HEALTH + CUserGame::usergame->GetGroupHealthID(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_HEALTH), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_HEALTH), text);

    // Ration values index the same names used for the journal.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_RATIONS + CUserGame::usergame->GetRations(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_RATIONS), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_RATIONS), text);

    // The pace setting also has a matching group of captions.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_PACE + CUserGame::usergame->GetPace(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_PACE), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_PACE), text);

    // The game supplies a string ID for the current weight category.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, CUserGame::usergame->GetWagonWeightStr(), text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_WEIGHT), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_WEIGHT), text);
    // A stop takes priority over the wagon flags. Once the
    // travel day ends, Camping takes priority over Waiting.
    memset(text, 0, sizeof text);
    if (simState != simstopped) {
        if (CUserGame::usergame->GetWagonCondition() & resting)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Resting");
        else if (CUserGame::usergame->GetWagonCondition() & delayed)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Delayed");
        else if (travelTics >= travelTicsPerDay)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Camping");
        else if (CUserGame::usergame->GetWagonCondition() & waiting)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Waiting");
        else if (wagonState == wagonmoving)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Moving");
        else
            // The remaining wagon states belong to the river.
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "River-crossing");
    } else
        SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Stopped");

    // Modeless status updates run after the current message.
    if (IsWindow(Main::hNonModalChild2))
        PostMessage(Main::hNonModalChild2, OTM_REFRESH_STATUS, 0, 0L);
}

// TRAVEL.CPP, lines 1781-1793.
// Check for events and restart the half-day timer at midday.
// Both midday and sunset refresh the condition display.
int TravelClass::UpdateHalfDay(HWND hDlg)
{
    if (trailTics % ticsPerHalfDay == 0) {
        ++timeOfDay;
        if (timeOfDay == 1) {
            GenerateRandomEvents(hDlg, timeOfDay);
            trailTics = 1;
        }
        UpdateConditions(hDlg);
    }
    return 0;
}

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

// TRAVEL.CPP, lines 1820-1836.
// Wait for the crossing interval to end before showing the result.
// Only a surviving party gets another event check and a fresh clock.
int TravelClass::UpdateRiverCrossing(HWND hDlg)
{
    if (trailTics % ticsPerRiverCrossing == 0) {
        Stop(hDlg);
        HandleRiverCrossingResults(hDlg);
        if (!CUserGame::usergame->PeopleCount()) {
            PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0L);
        } else {
            GenerateRandomEvents(hDlg, earlyAM);
            travelTics = trailTics = 1;
        }
    }
    return 0;
}

// TRAVEL.CPP, lines 1844-1875.
void TravelClass::UpdateTicCounts()
{
    ticsPerWaitDay = 25;
    ticsPerRiverCrossing = 110;
    ticsPerHalfDay = Main::simSpeed * kHalfDayMs / kTravelTickMs;
    if (timeOfDay <= 2)
        ticsPerHalfNight = Main::simSpeed * 9;
    else
        ticsPerHalfNight = Main::simSpeed * 3;

    if (CUserGame::usergame->GetPace() == steady) {
        travelTicsPerDay = ticsPerHalfDay * 2;
    } else {
        if (CUserGame::usergame->GetPace() == strenuous)
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight / 4;
        else
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight;
    }

    // At the start of a journey, use a twenty-mile day.
    if (CUserGame::usergame->GetMilesToday() == 0)
        ticsPerMile = travelTicsPerDay / 20;
    else
        ticsPerMile = travelTicsPerDay / CUserGame::usergame->GetMilesToday();
}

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

// Spend two seconds cycling river colors. The loop can hit the same
// 200 ms boundary more than once before the clock advances.
int TravelClass::WaitAtRiver(HWND)
{
    DWORD start_tick = timeGetTime();

    tics = 1;
    for (;;) {
        DWORD elapsed = timeGetTime() - start_tick;
        if (elapsed >= 2000) {
            break;
        }

        if (elapsed % 200 == 0) {
            ++tics;
            CycleColors();
        }
    }

    return 0;
}
