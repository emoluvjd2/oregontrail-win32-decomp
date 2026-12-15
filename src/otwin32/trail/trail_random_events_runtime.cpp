// RNDEVENT.CPP. Queue and roll the events for a day on the trail.
#include <string.h>
#include "usergame.h"
#include "eventapi.h"
#include "../app/random.h"
#include "trail_event_dialog_runtime.h"
#include "landmark.h"
#include "trail_event_table.h"

// RNDEVENT.CPP. Slot zero is unused. Notifications go to the main window.
CRandomEvent* CRandomEvent::events[35];
void* CurrentEvent::mainwind;

#pragma intrinsic(memset)
#pragma optimize("s", off)
#pragma optimize("t", on)

void CRandomEvent::SetPending(int state)
{
    pending = static_cast<short>(state);
}

void CWellAgain::SetPending(int state)
{
    pending = static_cast<short>(state);
    if (state == 0) {
        memset(people, 0, sizeof(people));
    }
}

void CDeath::SetPending(int state)
{
    pending = static_cast<short>(state);
    if (state == 0) {
        memset(drownedfolk, 0, sizeof(drownedfolk));
    }
}

void SetEvent(short e)
{
    CRandomEvent::events[e]->SetPending(1);
}

void ClearEvent(short e)
{
    CRandomEvent::events[e]->SetPending(0);
}

void SetWellEvent(short v)
{
    CRandomEvent::events[kWellAgainEvent]->SetPending(1);
    static_cast<CWellAgain*>(CRandomEvent::events[kWellAgainEvent])->people[v] = 1;
}

void SetDrowningEvent(short v)
{
    CRandomEvent::events[kPartyDeathEvent]->SetPending(1);
    static_cast<CDeath*>(CRandomEvent::events[kPartyDeathEvent])->drownedfolk[v] = 1;
}

// Queue one of three equally likely wagon failures for the event handler.
void BreakAPart()
{
    switch (random(3)) {
    case 0:
        SetEvent(kBrokenAxleEvent);
        break;
    case 1:
        SetEvent(kBrokenTongueEvent);
        break;
    case 2:
        SetEvent(kBrokenWheelEvent);
        break;
    }
}

// Mark the events due today. Several events can be pending together.
// The order of the tests determines which ones consume random draws.
void DaysEvents()
{
    const int fort_hall = 11, fort_kearney = 3, snake_river = 12;
    const int fort = 2, may = 4, september = 8;
    const int verycold = 0, cold = 1, warm = 3, hot = 4, veryhot = 5;
    const int veryrainy = 4, snowy = 5, verysnowy = 6;
    const int thunderstorm = 7, blizzard = 8, hail = 9;

    int WagonStopped;
    int StormPending;
    int BrokenPart = 0;
    int AfterFortHall = CUserGame::usergame->GetNextLandmark() > fort_hall;
    int weather;
    int temperature;
    int weight;
    long chanceofbreak;

    if (CUserGame::usergame->GetAccumsnow() > 3000) {
        SetEvent(kSnowBoundEvent);
    }

    if (CUserGame::usergame->GetTemperature() >= warm) {
        if (random(1000) < 7) {
            SetEvent(kSnakeBiteEvent);
        }
        if (random(1000) < 100) {
            SetEvent(kSpoiledMeatEvent);
        }
    }

    if (CUserGame::usergame->GetTotalFood() == 0 && random(1000) < 50) {
        SetEvent(kIndianHelpEvent);
    }

    if (CUserGame::usergame->MilesToNextLandmark() > 0 ||
        CLandmark::landmark->GetLandmarkType() != fort) {
        int month = CUserGame::usergame->SimTime.GetMonth();
        if (month >= may && month <= september &&
            random(1000) < 40) {
            SetEvent(kFoundFruitEvent);
        }
    }

    if (CUserGame::usergame->GetRestingDays() > 0 || CUserGame::usergame->GetWagonCondition() != 0) {
        WagonStopped = 1;
    } else {
        WagonStopped = 0;
    }

    weather = CUserGame::usergame->GetWeather();
    temperature = CUserGame::usergame->GetTemperature();
    if (weather == veryrainy || weather == snowy || weather == verysnowy ||
        weather == thunderstorm || weather == blizzard || weather == hail ||
        temperature == cold || temperature == verycold) {
        // Even a stopped wagon consumes this storm roll.
        if (random(1000) < 150 && !WagonStopped) {
            if (CUserGame::usergame->GetAccumrain() < 5 &&
                CUserGame::usergame->GetAccumsnow() == 0 &&
                CUserGame::usergame->GetNextLandmark() > fort_kearney &&
                CUserGame::usergame->GetNextLandmark() <= snake_river) {
                SetEvent(kDustStormEvent);
            } else {
                if (temperature == verycold || temperature == cold) {
                    SetEvent(kBlizzardEvent);
                }
                if (temperature == veryhot || temperature == hot) {
                    SetEvent(kThunderstormEvent);
                }
            }
        }
    }

    if (CRandomEvent::events[kDustStormEvent]->GetPending() != 0 ||
        CRandomEvent::events[kBlizzardEvent]->GetPending() != 0 ||
        CRandomEvent::events[kThunderstormEvent]->GetPending() != 0) {
        StormPending = 1;
    } else {
        StormPending = 0;
    }

    if (!StormPending && !WagonStopped &&
        random(1000) < 60) {
        if (temperature < veryhot && !AfterFortHall) {
            SetEvent(kFogEvent);
        }
        if (temperature == veryhot && AfterFortHall) {
            SetEvent(kHailEvent);
        }
    }

    if (random(1000) < 20) {
        if (random(1000) < 500) {
            SetEvent(kLostTrailEvent);
        } else {
            SetEvent(kWrongTrailEvent);
        }
    }

    if (AfterFortHall && random(1000) < 50) {
        if (random(1000) < 500) {
            SetEvent(kRoughTrailEvent);
        } else {
            SetEvent(kImpassableTrailEvent);
        }
    }

    chanceofbreak = AfterFortHall ? 70 : 40;
    if (random(1000) < (short)chanceofbreak) {
        switch (random(3)) {
        case 0:
            if (random(1000) < 500) {
                SetEvent(kBrokenArmEvent);
            } else {
                SetEvent(kBrokenLegEvent);
            }
            break;
        case 1:
            SetEvent(kSickOxEvent);
            break;
        case 2:
            BrokenPart = 1;
            BreakAPart();
            break;
        }
    }

    weight = CUserGame::usergame->GetWagonWeight();
    // Overloading gives each of two mishaps another chance, capped at
    // 500 per thousand. Skip the draw if that mishap is already marked.
    if (weight > 2750) {
        chanceofbreak = ((weight * 4 - 11000) * 125) / 1580;
        if (chanceofbreak > 500) {
            chanceofbreak = 500;
        }

        if (!BrokenPart &&
            random(1000) < (short)chanceofbreak) {
            BreakAPart();
        }
        if (CRandomEvent::events[kSickOxEvent]->GetPending() == 0 &&
            random(1000) < (short)chanceofbreak) {
            SetEvent(kSickOxEvent);
        }
    }

    if (random(1000) < 10) {
        switch (random(3)) {
        case 0:
            SetEvent(kLostPersonEvent);
            break;
        case 1:
            SetEvent(kLostOxEvent);
            break;
        case 2:
            SetEvent(kWagonFireEvent);
            break;
        }
    }

    if (random(1000) < 10) {
        if (random(1000) < 500) {
            SetEvent(kAbandonedWagonEvent);
        } else {
            SetEvent(kThiefEvent);
        }
    }

    if (CUserGame::usergame->GetAccumrain() <= 10 &&
        random(1000) < 500) {
        if (random(1000) < 400) {
            SetEvent(kNoGrassEvent);
        } else if (random(1000) < 400) {
            SetEvent(kNoWaterEvent);
        } else {
            SetEvent(kBadWaterEvent);
        }
    }

    if (CUserGame::usergame->MilesToNextLandmark() > 0 ||
        CLandmark::landmark->GetLandmarkType() != fort) {
        if ((short)(CUserGame::usergame->GetGroupHealth() / 15) + 1 > random(60)) {
            SetEvent(kSickPersonEvent);
        }
    }
}

// Release the daily event table's 34 objects. Slot zero is unused.
void cleanupevents()
{
    CRandomEvent** event_object = &CRandomEvent::events[1];

    do {
        CRandomEvent* object = *event_object;
        ++event_object;
        ::operator delete(object);
    } while (event_object <= &CRandomEvent::events[34]);
}

#pragma optimize("", on)
