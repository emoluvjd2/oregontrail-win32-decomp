// USERGAME.CPP. Daily travel, weather, health and initial game state.
#include "usergame.h"
#include "eventapi.h"
#include "usermsg.h"
#include "graves.h"
#include "trail_event_descriptor.h"
#include "trail_event_table.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "landmark.h"
#include "../app/main.h"

void initevents();
void cleanupevents();

int random(int limit);

struct WeatherEffects {
    short rain;
    short snow;
};

#pragma optimize("s", off)
#pragma optimize("t", on)

// MilesToday holds the planned distance. Cap it at the next landmark,
// credit the fraction actually traveled, then estimate tomorrow's mileage.
void CUserGame::UpdateMiles(int percentTraveled)
{
    short remaining_step = MilesToNext;
    short health = 10;
    short usefuloxen;
    short snoweffect;
    short i;
    short safeweight;
    int milesnumerator;
    int weighteffect;

    if (MilesToday > remaining_step) {
        MilesToday = remaining_step;
    }

    percentTraveled = MilesToday * percentTraveled;
    TotalMiles = (short)(TotalMiles + (short)(percentTraveled / 100));
    MilesToNext =
        (short)(remaining_step + (short)(percentTraveled / -100));

    snoweffect = (short)(4000 - Accumsnow);
    if (snoweffect < 0) {
        snoweffect = 0;
    }

    i = 0;
    do {
        short party_health_state = healthcondition[i];
        if (party_health_state != 0 && party_health_state != kDead) {
            --health;
        }
        ++i;
    } while (i < 5);

    // At most four healthy oxen pull. If none can, set the needox bit
    // and leave MilesToday at the distance used for today's calculation.
    usefuloxen = Oxen;
    if (SickOx != 0) {
        --usefuloxen;
    }
    if (usefuloxen > 4) {
        usefuloxen = 4;
    }
    if (usefuloxen <= 0) {
        WagonCondition = (unsigned short)(WagonCondition | 1);
        return;
    }

    // The load allowance counts the entire herd, including a sick ox.
    if (Oxen > 8) {
        safeweight = 2400;
    } else {
        safeweight = (short)(Oxen * 250);
    }

    weighteffect =
        (safeweight * 100) /
        GetWagonWeight();
    if (weighteffect > 125) {
        weighteffect = 125;
    }

    // Here safeweight changes units from pounds to steady-pace miles.
    // The base drops from 20 to 12 after Fort Laramie (landmark 5).
    safeweight = (short)((NextLandmark <= 5) ? 20 : 12);
    milesnumerator = (int)safeweight * (Pace + 2) * snoweffect * usefuloxen * health;

    // Normalize for four oxen, steady pace (2), clear ground (4000)
    // and full health (10). Drop fractional miles before adjusting for load.
    weighteffect = ((milesnumerator / 320000) * weighteffect) / 100;
    if (weighteffect < 1 && snoweffect != 0) {
        weighteffect = 1;
    }
    if (WagonCondition != 0) {
        weighteffect = 0;
    }

    MilesToday = (short)weighteffect;
}

// Higher GroupHealth means worse health. Carry forward nine tenths
// of yesterday's score and apply healthrisk for this day only.
void CUserGame::UpdatePartyHealth()
{
    short i;
    short sickpeople;
    short paceeffect;
    short temperatureeffect;
    short clothingeffect;
    short food_total;
    short foodeffect;
    short weather;
    short condition;

    sickpeople = 0;
    paceeffect = sickpeople;
    temperatureeffect = sickpeople;
    clothingeffect = sickpeople;
    i = 0;

    // Skip healthy (0) and dead (15) travelers. Count the sick before
    // advancing their timers, so the last day of an illness still counts.
    do {
        if (healthcondition[i] != 0 &&
            healthcondition[i] != kDead) {
            ++sickpeople;
            --healthcounter[i];
            if (healthcounter[i] <= 0) {
                healthcounter[i] = 0;
                SetWellEvent(i);
                healthcondition[i] = 0;
            }
        }
        ++i;
    } while (i < 5);

    // Rest and wagon trouble suppress the pace penalty. Rain adds one point.
    // Snow, thunderstorms, blizzards and hail add two.
    if (RestingDays == 0 && WagonCondition == 0) {
        paceeffect = (short)(Pace * 2 + 2);
        weather = Weather;
        if (weather >= 3 && weather <= 9) {
            ++paceeffect;
            if (weather >= 5) {
                ++paceeffect;
            }
        }
    }

    // The same local now holds a temperature band. Cool (2) and warm (3)
    // carry no temperature penalty.
    weather = Temperature;
    if (weather > 3) {
        temperatureeffect = (short)(weather - 3);
    } else if (weather < 2) {
        temperatureeffect = (short)(2 - weather);
    }

    if (PeopleCount() != 0) {
        clothingeffect =
            (short)(5 -
                    Clothing /
                        PeopleCount() -
                    Temperature * 2);
    }
    if (clothingeffect < 0) {
        clothingeffect = 0;
    }

    food_total =
        (short)(Food + PerishableFood);
    foodeffect = 16;
    if (food_total != 0) {
        foodeffect = (short)(Rations * 2);
    }

    // Inadequate clothing or an empty food supply adds one point to this
    // decaying factor, even when both shortages occur together.
    unknownhealthfactor =
        (short)((unknownhealthfactor - 1) / 2);
    if (clothingeffect != 0 || food_total == 0) {
        ++unknownhealthfactor;
    }

    condition =
        (short)(unknownhealthfactor +
                (GroupHealth * 9) / 10 +
                healthrisk +
                foodeffect +
                clothingeffect +
                temperatureeffect +
                paceeffect +
                sickpeople);
    GroupHealth = condition;

    // Both events can be pending on the same day. Capping the score
    // at 139 still leaves it above the threshold for eating an ox.
    if (condition > 139) {
        if (PeopleCount() > 0) {
            SetEvent(kSickPersonEvent);
            GroupHealth = 139;
        }
    }

    if (GroupHealth > 130 &&
        (short)(Food + PerishableFood) == 0 &&
        Oxen != 0) {
        SetEvent(kEatAnOxEvent);
    }

    healthrisk = 0;
}

// A delayed party still ages, eats and faces events.
void CUserGame::ANewDay(int percentTraveled)
{
    short days;
    short resting;
    short condition;

    SimTime.NextDay();
    condition = WagonCondition;
    // Delays from rest, a stop or a river crossing share one countdown.
    // When the timer expires, clear rest (0x10), delay (0x20) and
    // river wait (0x40) together. Missing oxen or parts stay flagged.
    resting = condition & 0x10;
    if (resting == 0 && (condition & (delayed | waiting)) == 0) {
        UpdateMiles(percentTraveled);
    } else {
        days = (short)(RestingDays - 1);
        RestingDays = days;
        if (days == 0) {
            if (resting != 0) {
                WagonCondition = condition ^ 0x10;
            }
            condition = WagonCondition;
            if ((condition & delayed) != 0) {
                WagonCondition = condition ^ delayed;
            }
            condition = WagonCondition;
            if ((condition & waiting) != 0) {
                WagonCondition = condition ^ waiting;
            }
        }
    }

    // Check for a grave before rolling the weather.
    // Health sees the food left after today's meal. Resolve events last.
    if (CGrave::grave->GraveToday()) {
        SetEvent(kGraveSiteEvent);
    }

    UpdateWeather();
    UpdateFood();
    UpdatePartyHealth();
    DaysEvents();
}

// Clear the previous party's supplies, health and route history.
// Setup supplies the new names, occupation and departure date.
void CUserGame::NewGame()
{
    MilesToNext = 0;
    MilesToday = 0;
    TotalLandmarks = 0;
    TotalMiles = 0;
    WagonCondition = 0;
    healthrisk = 0;
    unknownhealthfactor = 0;
    GroupHealth = 0;
    RestingDays = 0;
    Pace = 0;
    Rations = 0;
    Occupation = 0;
    CurrentTalker = 0;
    SickOx = 0;
    LastHunt = 0;
    PerishableFood = 0;
    Food = 0;
    Tongues = 0;
    Axles = 0;
    Wheels = 0;
    Bullets = 0;
    Clothing = 0;
    Oxen = 0;
    Money = 0;

    for (int party_slot = 0; party_slot < 5; ++party_slot) {
        healthcondition[party_slot] = 0;
        healthcounter[party_slot] = 0;
    }

    for (int route_slot = 0; route_slot < 20; ++route_slot) {
        Visited[route_slot] = 0;
    }

    NextLandmark = 0;

    int last = EventRange::lastevent;
    for (int i = EventRange::firstevent; i <= last; ++i)
        ClearEvent((short)i);

    CUserMessage::usermessage.message1stPerson[0] = '\0';
    CUserMessage::usermessage.message2ndPerson[0] = '\0';
}

// USERGAME.CPP keeps the WEATHER_1 handle and the locked table for a full
// session. The Win16 debug records name them separately.
struct WeatherData {
    HGLOBAL hWeather;
    short *lpWeather;
};
static WeatherData weatherData;

#pragma optimize("w", on)
// The weather table pairs monthly temperatures with storm chances.
void CUserGame::UpdateWeather()
{
    WeatherEffects effects = {0, 0};
    short zone = CLandmark::landmark->GetZone();
    short ChangeWeather = (short)random(2);
    int weather = Weather;

    // Thunderstorms, blizzards, hail and fog force a new sky roll.
    // Dust storms (10) still use the coin flip.
    if (weather >= 7 && (weather <= 9 || weather == 11)) {
        ChangeWeather = 1;
    }
    if (ChangeWeather != 0) {
        Weather = (short)random(3);
    }

    int zone_offset = (int)zone * 12;
    int weather_index = SimTime.month + zone_offset;
    short t = weatherData.lpWeather[weather_index];
    t = (short)(t + random(40));
    Temperature = (short)(t / 20);
    // The six zones have one row of temperatures and one row of storm
    // probabilities each. Both sets use a twelve-month calendar.
    int precip = weatherData.lpWeather[72 + SimTime.month + zone_offset] > random(1000);

    // Windows compares the raw monthly value plus the draw, before
    // division by 20. The Mac compares the resulting temperature band.
    if (precip != 0) {
        if (t <= 1) {
            Weather = 5;
            if (random(100) < 30) {
                Weather = 6;
            }
        } else {
            Weather = 3;
            if (random(100) < 30) {
                Weather = 4;
            }
        }

        switch (Weather) {
        case 3:
            effects.rain = 20;
            break;
        case 4:
            effects.rain = 80;
            break;
        case 5:
            effects.snow = 160;
            break;
        case 6:
            effects.snow = 640;
            break;
        }
    }

    // Keep 90 percent of the prior rain and 97 percent of the snow.
    // Temperatures above cool or heavy rain melt up to 500 snow units,
    // with ten units of meltwater contributing one unit of rain.
    effects.rain =
        (short)(effects.rain +
                ((int)Accumrain * 9) / 10);
    Accumrain = effects.rain;

    {
        int remaining_snow = ((int)Accumsnow * 97) / 100;
        short snow_cover = effects.snow;
        snow_cover = (short)(snow_cover + remaining_snow);
        Accumsnow = snow_cover;

        if (Temperature > 2 || Weather == 4) {
            short meltedsnow = 500;
            if (snow_cover < 500) {
                meltedsnow = snow_cover;
            }
            Accumsnow = (short)(snow_cover - meltedsnow);
            Accumrain =
                (short)(effects.rain + meltedsnow / 10);
        }
    }
}
#pragma optimize("w", off)

#pragma code_seg(".text")
// USERGAME.CPP, lines 888-919.
// Prepare the weather and event tables before starting the party.
// Load the first landmark before looking up its zone's grave.
void InitGameData()
{
    if (!CUserGame::usergame)
        CUserGame::usergame = new CUserGame;
    if (!CLandmark::landmark)
        CLandmark::landmark = new CLandmark;
    if (!CGrave::grave)
        CGrave::grave = new CGrave;

    weatherData.hWeather = LoadResource(Main::hInstance,
        FindResource(Main::hInstance, "WEATHER_1", MAKEINTRESOURCE(1200)));
    weatherData.lpWeather = (short *)LockResource(weatherData.hWeather);
    initevents();

    if (CUserGame::usergame)
        CUserGame::usergame->NewGame();
    if (CLandmark::landmark)
        CLandmark::landmark->InitData(0);
    if (CGrave::grave)
        CGrave::grave->LoadGrave();
}
#pragma code_seg()

// USERGAME.CPP, lines 934-951.
// Clear the three shared pointers so the next game can create fresh
// objects. Release the event table and weather resource with them.
void CleanupGameData()
{
    if (CUserGame::usergame) {
        delete CUserGame::usergame;
        CUserGame::usergame = 0;
    }
    if (CLandmark::landmark) {
        delete CLandmark::landmark;
        CLandmark::landmark = 0;
    }
    if (CGrave::grave) {
        delete CGrave::grave;
        CGrave::grave = 0;
    }
    cleanupevents();
    FreeResource(weatherData.hWeather);
}

#pragma optimize("", on)
