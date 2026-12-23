// USERGAME.CPP. Set up the party and advance the journey one day at a time.
#include <stdio.h>
#include <string.h>
#include "../constant.h"
#include "usergame.h"
#include "eventapi.h"
#include "usermsg.h"
#include "graves.h"
#include "trail_event_descriptor.h"
#include "trail_event_table.h"

#include "landmark.h"
#include "../app/main.h"
#include "../app/random.h"

const int kMaxWeightPercent = 125;
const int resting = 16;

struct WeatherEffects {
    short rain;
    short snow;
};

const int peoplemax = 5;
const int january = 0, march = 2, april = 3, may = 4, june = 5, july = 6, august = 7;

// USERGAME.CPP, lines 240-254. The wagon leader is only chosen as a last resort.
short CUserGame::GetVictim()
{
    short alive[peoplemax] = { 0, 0, 0, 0, 0 };
    short i;
    short count = 0;

    for (i = 1; i < peoplemax; ++i) {
        if (GetHealthCondition(i) != dead)
            alive[count++] = i;
    }
    if (!count)
        return 0;
    else
        return alive[random(count)];
}

// The journey starts in the chosen month. The log starts in January.
// March can have snow on the ground. Later departures start with none.
void CUserGame::InitMonth(short startMonth)
{
    short temperature;

    SimTime.InitMonth(startMonth);
    LogTime.InitMonth(january);
    Weather = clear;
    Accumsnow = 0;
    switch (startMonth) {
    case march:
        temperature = 33;
        Accumrain = 500;
        Accumsnow = random(1200);
        break;
    case april:
        temperature = 46;
        Accumrain = 400;
        break;
    case may:
        temperature = 55;
        Accumrain = 300;
        break;
    case june:
        temperature = 65;
        Accumrain = 200;
        break;
    case july:
        temperature = 70;
        Accumrain = 100;
        break;
    case august:
        temperature = 68;
        Accumrain = 0;
        break;
    default:
        FatalAppExit(0, OT_TEXT_INVALID_MONTH);
    }
    // Add the random variation to the monthly baseline before converting to a band.
    Temperature = (temperature + random(40)) / 20;
    Accumrain += random(100);
}

// USERGAME.CPP, lines 336-380. Set the starting cash in cents and load
// the occupation name used in the journey record.
void CUserGame::InitOccupation(short occupation)
{
    Occupation = occupation;
    const int firstOccupationName = 160;
    switch (occupation) {
    case banker:
        Money = bankermoney;
        break;
    case blacksmith:
        Money = blacksmithmoney;
        break;
    case carpenter:
        Money = carpentermoney;
        break;
    case doctor:
        Money = doctormoney;
        break;
    case farmer:
        Money = farmermoney;
        break;
    case merchant:
        Money = merchantmoney;
        break;
    case saddlemaker:
        Money = saddlemakermoney;
        break;
    case teacher:
        Money = teachermoney;
        break;
    default:
        printf(OT_TEXT_INVALID_JOB);
    }
    LoadString(Main::hInstance, firstOccupationName + occupation, (LPSTR)OccupationWord,
               sizeof(OccupationWord));
}

// Choose distinct names before replacing the leader's name with the default.
void CUserGame::InitNames()
{
    const int firstNameResource = 16, nameCount = 21;
    short index;
    int used[nameCount];
    char candidate[40];

    for (index = 0; index < nameCount; ++index)
        used[index] = 0;

    short i = 0;
    for (;;) {
        if (i >= peoplemax) {
            // The leader still consumes one draw before receiving the default name.
            strncpy(name[0], "USERNAME", sizeof(name[0]));
            return;
        }
        short choice;
        do {
            choice = random(nameCount);
        } while (used[choice] != 0);

        used[choice] = 1;
        LoadString(Main::hInstance, firstNameResource + choice, candidate, sizeof(candidate));
        strncpy(name[i], candidate, sizeof(name[i]));
        ++i;
    }
}

// USERGAME.CPP, lines 437-447.
// Record the stop on arrival, then load the next landmark and its zone's grave.
void CUserGame::UpdateLandmark(short branch)
{
    if (MilesToNext)
        return;

    CurrentTalker = random(TalkersPerLandmark);
    Visited[TotalLandmarks++] = NextLandmark;
    NextLandmark = CLandmark::landmark->GetNextLandmark(branch);
    MilesToNext = CLandmark::landmark->GetDistance(branch);
    CLandmark::landmark->InitData(NextLandmark);
    CGrave::grave->LoadGrave();
}

// USERGAME.CPP. The daily ration depends on the number still living.
short CUserGame::PeopleCount()
{
    short living = 0;
    short i = 0;
    do {
        if (healthcondition[i] != kDead) {
            ++living;
        }
        ++i;
    } while (i < peoplemax);

    return living;
}

// Keep the WEATHER_1 resource locked while a game is active.
static short *lpWeather;
static HGLOBAL hWeather;

// The weather table pairs monthly temperatures with storm chances.
void CUserGame::UpdateWeather()
{
    WeatherEffects effects = {0, 0};
    short zone = CLandmark::landmark->GetZone();
    short ChangeWeather = (short)random(2);
    int weather = Weather;

    // Thunderstorms, blizzards, hail and fog force a new sky roll.
    // A dust storm still gets the coin flip.
    if (weather >= thunderstorm && (weather <= hail || weather == fog)) {
        ChangeWeather = 1;
    }
    if (ChangeWeather != 0) {
        Weather = (short)random(3);
    }

    int zone_offset = (int)zone * months;
    int weather_index = SimTime.month + zone_offset;
    short t = lpWeather[weather_index];
    t = (short)(t + random(40));
    Temperature = (short)(t / 20);
    // The table holds six rows of monthly temperatures, then six rows
    // of precipitation chances per thousand, one row for each zone.
    int precip =
        lpWeather[6 * months + SimTime.month + zone_offset] > random(1000);

    // Windows compares the raw monthly value plus the draw, before
    // division by 20. The Mac compares the resulting temperature band.
    if (precip != 0) {
        if (t <= 1) {
            Weather = snowy;
            if (random(100) < 30) {
                Weather = verysnowy;
            }
        } else {
            Weather = rainy;
            if (random(100) < 30) {
                Weather = veryrainy;
            }
        }

        switch (Weather) {
        case rainy:
            effects.rain = 20;
            break;
        case veryrainy:
            effects.rain = 80;
            break;
        case snowy:
            effects.snow = 160;
            break;
        case verysnowy:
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

        if (Temperature > cool || Weather == veryrainy) {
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

// Use perishable food before regular stores. At ten pounds a day or
// more, set aside one pound of regular food for the meal if available.
void CUserGame::UpdateFood()
{
    short totaleats = (short)(PeopleCount() * (3 - GetRations()));

    if (totaleats >= 10 && Food > 0) {
        Food = (short)(Food - 1);
        PerishableFood = (short)(PerishableFood + (1 - totaleats));
    } else {
        PerishableFood = (short)(PerishableFood - totaleats);
    }

    if (PerishableFood < 0) {
        Food = (short)(Food + PerishableFood);
        PerishableFood = 0;

        if (Food < 0) {
            Food = 0;
        }
    }
}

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
        if (party_health_state != healthy && party_health_state != kDead) {
            --health;
        }
        ++i;
    } while (i < peoplemax);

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
        WagonCondition = (unsigned short)(WagonCondition | needox);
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
    if (weighteffect > kMaxWeightPercent) {
        weighteffect = kMaxWeightPercent;
    }

    // Here safeweight changes units from pounds to steady-pace miles.
    // The base drops from 20 to 12 after Fort Laramie.
    safeweight = (short)((NextLandmark <= fort_laramie) ? 20 : 12);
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
        if (healthcondition[i] != healthy &&
            healthcondition[i] != kDead) {
            ++sickpeople;
            --healthcounter[i];
            if (healthcounter[i] <= 0) {
                healthcounter[i] = 0;
                SetWellEvent(i);
                healthcondition[i] = healthy;
            }
        }
        ++i;
    } while (i < peoplemax);

    // Rest and wagon trouble suppress the pace penalty. Rain adds one point.
    // Snow, thunderstorms, blizzards and hail add two.
    if (RestingDays == 0 && WagonCondition == 0) {
        paceeffect = (short)(Pace * 2 + 2);
        weather = Weather;
        if (weather >= rainy && weather <= hail) {
            ++paceeffect;
            if (weather >= snowy) {
                ++paceeffect;
            }
        }
    }

    // The same local now holds a temperature band. Cool and warm have no penalty.
    weather = Temperature;
    if (weather > warm) {
        temperatureeffect = (short)(weather - warm);
    } else if (weather < cool) {
        temperatureeffect = (short)(cool - weather);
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

    food_total = GetTotalFood();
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
        GetTotalFood() == 0 &&
        Oxen != 0) {
        SetEvent(kEatAnOxEvent);
    }

    healthrisk = 0;
}

// A delayed party still ages, eats and faces events.
void CUserGame::ANewDay(int percentTraveled)
{
    short days;
    short atRest;
    short condition;

    SimTime.NextDay();
    condition = WagonCondition;
    // Delays from rest, a stop or a river crossing share one countdown.
    // When the timer expires, clear rest (0x10), delay (0x20) and
    // river wait (0x40) together. Missing oxen or parts stay flagged.
    atRest = condition & resting;
    if (atRest == 0 && (condition & (delayed | waiting)) == 0) {
        UpdateMiles(percentTraveled);
    } else {
        days = (short)(RestingDays - 1);
        RestingDays = days;
        if (days == 0) {
            if (atRest != 0) {
                WagonCondition = condition ^ resting;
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
    Pace = steady;
    Rations = filling;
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

    for (int party_slot = 0; party_slot < peoplemax; ++party_slot) {
        healthcondition[party_slot] = healthy;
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

// Credit the remaining miles on arrival at a landmark.
void CUserGame::Arrived()
{
    TotalMiles += MilesToNext;
    MilesToNext = 0;
}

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

    hWeather = LoadResource(Main::hInstance,
        FindResource(Main::hInstance, "WEATHER_1", MAKEINTRESOURCE(1200)));
    lpWeather = (short *)LockResource(hWeather);
    initevents();

    if (CUserGame::usergame)
        CUserGame::usergame->NewGame();
    if (CLandmark::landmark)
        CLandmark::landmark->InitData(0);
    if (CGrave::grave)
        CGrave::grave->LoadGrave();
}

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
    FreeResource(hWeather);
}
