// Keep the calendar, wagon and party in step as each day passes.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"


// A saved trip contains the party and its supplies. Local prices
// are calculated from the landmark when the player shops or trades.

#include "usergame.h"
#include "usermsg.h"
// The store and trade dialogs use the same base prices.
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"
// USERGAME.CPP. Calendar, wagon, party and daily travel.

#include <time.h>
// InitGameData locks one weather table for the entire game.
// The resource handle is needed again when the window closes.
// The party, route and last grave also survive a restart of the trip.
//
// NewGame resets the party without reallocating these records.

// NextDay adjusts February when the year changes.
// InitNames draws without replacement from the name strings.
// lpWeather points into the locked WEATHER_1 resource.
// Store prices are in cents, before the landmark adjustment.
static short monthdays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
const int numnames = 21;
static short *lpWeather;
long basecosts[] = {
    oxcost, clothescost, bulletcost, wheelcost, axlecost, tonguecost, foodcost, dollarcost
};
static char GameFormatVersion[] = "1.0";
static char Company[] = "MECC";
static char GameName[] = OT_TEXT_PRODUCT_TITLE;

// The active game and the weather resource survive window changes.
CUserGame *usergame = 0;
static unsigned int hWeather;

// The calendar tracks the date even on days the wagon stays put.
// Recovery notices are queued separately for each traveler.

// UpdatePartyHealth clears the illness when the counter reaches zero.
// SetWellEvent saves the party index for the notice.

// ANewDay advances the calendar before computing the weather or meals.
// A rest day, a delay and a wait at a river all advance the date.
//
// Days start at one and months at zero. The first day of a year
// therefore has day 1 and month 0.

// USERGAME.CPP, lines 61-73. Advance the display date by one day.
// At New Year, set February's length for the newly entered year.
void CSimTime::NextDay() {
    if (++day > monthdays[month]) {
        day = 1;
        if (++month > 11) {
            month = 0;
            if (++year % 4)  // February gets a leap day every fourth year.
                monthdays[1] = 28;
            else
                monthdays[1] = 29;
        }
    }
    FormatDate();
}

/*
 * USERGAME.CPP, lines 89-99.
 *
 * Format the current date for the trail display.
 *
 * The month index doubles as a string resource number.
 * LoadString starts the display buffer with that name and
 * allows room for the terminating zero.
 *
 * The day and year are decimal numbers without
 * leading zeroes. The arrays ds and yrs hold day
 * and year digits while strcat appends them to the
 * displayed month.
 */
void CSimTime::FormatDate()
{
    char ds[4];
    char yrs[5];
    // Month IDs start at zero. Append the day and year in decimal.
    LoadString(Main::hInstance, month, (LPSTR)DateString, 15);
    strcat(DateString, " ");
    strcat(DateString, itoa(day, ds, 10));
    strcat(DateString, ", ");
    strcat(DateString, itoa(year, yrs, 10));
}

/*
 * USERGAME.CPP, lines 115-121.
 *
 * Start the selected month in 1848.
 *
 * The caller supplies a zero-based month number. SimTime
 * follows travel days and LogTime provides a separate
 * date for the journey log.
 *
 * Each clock keeps its own display string.
 * Format it immediately so the first display
 * includes the chosen date before NextDay
 * has run.
 */
void CSimTime::InitMonth(short m)
{
    month = m;
    year = 1848;
    day = 1;
    FormatDate();
}

/*
 * USERGAME.CPP, lines 139-144.
 *
 * Stamp a new game record with the identifiers used by GameOK.
 *
 * The three character arrays belong to each game. The matching
 * strings at file scope describe this version of the program.
 *
 * The constructor supplies the company, product and file
 * format. NewGame handles the part of the record that
 * changes with each journey.
 *
 * Loading a saved game can replace the copies in the
 * record. GameOK then compares those copies with the
 * program's strings.
 */
CUserGame::CUserGame()
{
    strcpy(mecc, Company);
    strcpy(productname, GameName);
    strcpy(version, GameFormatVersion);
}

/*
 * USERGAME.CPP, lines 161-170.
 *
 * Validate the saved game's
 * identifiers.
 *
 * Return one when all three checks pass. A difference
 * in either name rejects the record, even when the
 * format is familiar.
 *
 * The version check uses the ordering of the text
 * itself. It permits earlier strings and rejects
 * later ones. It does not parse major or minor
 * version numbers.
 */
int CUserGame::GameOK()
{
    int badco = strcmp(mecc, Company);
    int badname = strcmp(productname, GameName);
    int badver = strcmp(version, GameFormatVersion) > 0;

    if (badco || badname || badver)
        return 0;
    return 1;
}

/*
 * USERGAME.CPP, lines 184-196.
 *
 * Compute the loaded weight used for travel and the wagon display.
 *
 * Only whole boxes of twenty bullets contribute to the
 * load. Food and fresh meat already use the same weight
 * units as the wagon.
 *
 * Oxen pull the wagon and do not ride in it. The weight here
 * includes neither the oxen nor the travelers.
 */
short CUserGame::GetWagonWeight()
{
    return clothesweight * Clothing +
           (Bullets / 20) * boxbulletsweight +
           wheelweight * Wheels +
           axleweight * Axles +
           tongueweight * Tongues +
           Food +
           PerishableFood +
           emptywagonweight;

    // GetWagonWeightStr and UpdateMiles both use this total.
}

/*
 * USERGAME.CPP, lines 210-223.
 *
 * Select the resource number for the wagon's weight
 * description.
 *
 * String 144 describes the lightest load. Three heavier
 * descriptions follow it in order.
 *
 * Each test looks at the same weight. A load exactly on a
 * threshold keeps the lighter description.
 */
unsigned int CUserGame::GetWagonWeightStr()
{
    unsigned int strid = 144;
    int w = GetWagonWeight();

    if (w > middling)
        ++strid;
    if (w > heavy)
        ++strid;
    if (w > overweight)
        ++strid;

    return strid;
}

/*
 * USERGAME.CPP, lines 240-254.
 *
 * Pick a living traveler for an event.
 *
 * Return a party index. Index zero belongs to the leader, who
 * is spared while another traveler is alive.
 *
 * Collect the eligible indices first so each
 * traveler has the same chance even after deaths
 * leave gaps in the party.
 *
 * If the list is empty, return zero. Passing zero to random
 * would leave no valid index to choose.
 */
short CUserGame::GetVictim()
{
    short alive[peoplemax] = { 0, 0, 0, 0, 0 };
    short i;
    short j = 0;
    // Slot zero is the leader. Choose a living companion if possible.
    for (i = 1; i < peoplemax; ++i) {
        if (GetHealthCondition(i) != dead)
            alive[j++] = i;
    }
    if (!j)
        return 0;
    else
        return alive[random(j)];
}

/*
 * USERGAME.CPP, lines 269-316.
 *
 * Set the departure date and initial weather.
 *
 * The departure month selects one of six sets of starting
 * conditions, March through August. The log clock starts in
 * January regardless of departure.
 *
 * March is the only month that draws an initial
 * snow depth. Later months start with less rain
 * and no snow.
 */
void CUserGame::InitMonth(short m)
{
    short temp;

    SimTime.InitMonth(m);
    LogTime.InitMonth(january);
    Weather = clear;
    Accumsnow = 0;
    switch (m) {

    case march:
        temp = 33;
        Accumrain = 500;
        Accumsnow = random(1200);
        break;

    case april:
        temp = 46;
        Accumrain = 400;
        break;

    case may:
        temp = 55;
        Accumrain = 300;
        break;

    case june:
        temp = 65;
        Accumrain = 200;
        break;

    case july:
        temp = 70;
        Accumrain = 100;
        break;

    case august:
        temp = 68;
        Accumrain = 0;
        break;

    default:
        FatalAppExit(0, OT_TEXT_INVALID_MONTH);
    }
    // Add the random variation to the monthly baseline before converting to a band.
    Temperature = (temp + random(40)) / 20;
    Accumrain += random(100);
}

/*
 * USERGAME.CPP, lines 336-380.
 *
 * Set the leader's occupation and the party's starting cash.
 *
 * The occupation number identifies both a starting
 * balance and a string in the occupation list. Money
 * is stored in cents.
 *
 * Several occupations can start with the same
 * amount. Keep the cases separate so each uses its
 * own constant and the string lookup still uses the
 * player's actual choice.
 *
 * The default branch prints a diagnostic. It leaves the
 * current balance alone and falls through to the same name
 * lookup as the valid cases.
 */
void CUserGame::InitOccupation(short occ)
{
    Occupation = occ;
    switch (occ) {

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

    LoadString(Main::hInstance, 160 + occ, (LPSTR)OccupationWord, sizeof(OccupationWord));

    // The occupation label is saved with the party.
}

/*
 * USERGAME.CPP, lines 396-419.
 *
 * Populate the party with suggested names.
 *
 * The string table contains 21 choices. The
 * used array records which indices have already
 * been drawn so two travelers never draw the
 * same entry.
 *
 * The first draw also counts toward that limit. The leader's
 * suggested name is replaced with USERNAME only after the
 * whole group has been named.
 */
void CUserGame::InitNames()
{
    signed char namebuf[40];
    int used[numnames];
    short i, j;

    for (i = 0; i < numnames; ++i)
        used[i] = 0;

    for (i = 0; i < peoplemax; ++i) {
        do {
            j = random(numnames);
        } while (used[j]);
        used[j] = 1;

        // String 16 starts the list of suggested names.
        LoadString(Main::hInstance, 16 + j, namebuf, sizeof(namebuf));

        SetName(i, namebuf);
    }

    SetName(0, "USERNAME");

}

/*
 * USERGAME.CPP, lines 437-447.
 *
 * Move the route record to the next leg of the journey.
 *
 * The branch selects a destination and distance from the
 * current landmark. Read both values before replacing
 * that landmark's data.
 *
 * While miles remain, the current route stays unchanged. Once
 * the party arrives, append the stop to Visited and pick a
 * speaker for the new location.
 *
 * Load the grave record last so grave events refer to
 * the updated route.
 */
void CUserGame::UpdateLandmark(short branch)
{
    if (!MilesToNext) {
        CurrentTalker = random(TalkersPerLandmark);
        Visited[TotalLandmarks++] = NextLandmark;  // Save the stop before moving on.
        NextLandmark = landmark->GetNextLandmark(branch);
        MilesToNext = landmark->GetDistance(branch);
        landmark->InitData(NextLandmark);
        grave->LoadGrave();
    }
}

/*
 * USERGAME.CPP, lines 462-472.
 *
 * Count the travelers who are still alive.
 *
 * The party has a fixed number of slots. A death
 * changes a slot's health condition and leaves its
 * index in place.
 *
 * The result includes the leader as well as sick or
 * injured companions. Daily food and clothing calculations
 * use this count.
 */
short CUserGame::PeopleCount()
{
    short i;
    short people = 0;

    for (i = 0; i < peoplemax; ++i) {
        if (GetHealthCondition(i) != dead)
            ++people;
    }
    return people;
}

/*
 * USERGAME.CPP, lines 488-575.
 *
 * Choose the day's weather and update the accumulated
 * rain and snow.
 *
 * The weather resource contains monthly values for each climate
 * zone. The current landmark selects the zone.
 *
 * The snow test uses the raw temperature roll t.
 * The displayed temperature is a band obtained by
 * dividing by twenty, so a cold display alone does
 * not imply snow.
 */
void CUserGame::UpdateWeather()
{
    int ChangeWeather;
    short t = Temperature;
    short raintoday = 0;
    short snowtoday = 0;
    int precip = 0;
    short zone = landmark->GetZone();
    long raintemp, snowtemp;
    short meltedsnow;

    ChangeWeather = random(2);

    // Storms, blizzards, hail and fog last only one day.
    // Draw above even for states that always change.
    switch (Weather) {
    case thunderstorm:
    case blizzard:
    case hail:
    case fog:
        ChangeWeather = 1;
        break;
    }
    if (ChangeWeather)
        Weather = random(3);

    // Monthly temperatures occupy the first six rows of the table.
    // Select a column by month and a row by climate zone.

    t = (lpWeather + zone * months)[SimTime.GetMonth()];
    t += random(40);
    Temperature = t / 20;

    // The next six rows hold precipitation chances per thousand.

    precip = random(1000) < (lpWeather + (zone + 6) * months)[SimTime.GetMonth()];
    if (precip) {
        if (t <= 1) {
            Weather = snowy;
            if (random(100) < 30)
                Weather = verysnowy;
        } else {

            Weather = rainy;
            if (random(100) < 30)
                Weather = veryrainy;
        }

        // A heavy fall contributes four times the regular amount.
        // This is the increase before any melting.
        switch (Weather) {
        case verysnowy:
            snowtoday = 640;
            break;
        case snowy:
            snowtoday = 160;
            break;
        case veryrainy:
            raintoday = 80;
            break;
        case rainy:
            raintoday = 20;
            break;
        }
    }

    // Lose one tenth of accumulated rain before adding today's rain.

    raintemp = Accumrain * 9L / 10 + raintoday;
    Accumrain = raintemp;

    // Snow loses three percent per day before the thaw.

    snowtemp = Accumsnow * 97L / 100 + snowtoday;
    Accumsnow = snowtemp;

    // A thaw converts ten units of snow into one unit of rain.
    // Heavy rain also causes a thaw, regardless of temperature.

    if (Temperature > cool || Weather == veryrainy) {
        meltedsnow = 500;
        if (Accumsnow < 500)
            meltedsnow = Accumsnow;
        Accumsnow -= meltedsnow;
        Accumrain += meltedsnow / 10;
    }

}

/*
 * USERGAME.CPP, lines 591-610.
 *
 * Deduct one day's rations for every
 * survivor.
 *
 * The party normally eats fresh meat first. For a meal
 * of at least ten pounds, reserve one pound of preserved
 * food if any remains.
 *
 * A negative fresh balance represents the part of the meal
 * still to be taken from preserved supplies. Neither balance
 * can finish below zero.
 */
void CUserGame::UpdateFood()
{
    short totaleats;

    totaleats = PeopleCount() * (3 - GetRations());

    // Large meals always include preserved food if available.
    if (totaleats >= 10 && Food > 0) {
        --Food;
        PerishableFood -= totaleats - 1;
    } else
        PerishableFood -= totaleats;

    if (PerishableFood < 0) {
        Food += PerishableFood;
        PerishableFood = 0;
        if (Food < 0)
            Food = 0;
    }
}

/*
 * USERGAME.CPP, lines 626-697.
 *
 * Credit today's travel and estimate the next
 * day's distance.
 *
 * The argument is the percentage of the planned mileage
 * actually covered. Apply it after limiting the distance
 * to the next stop.
 *
 * Tomorrow's estimate combines snow, health, pace, oxen
 * and load. The wagon must be able to move before the
 * party can use that estimate.
 */
void CUserGame::UpdateMiles(int percentTraveled)
{
    short i;
    short snoweffect;
    const short besthealth = 10;
    short health = besthealth;
    short usefuloxen;
    long weighteffect;
    short steadypacemiles;
    long milesnumerator;
    long milesdenominator;
    long milestoday;

    short safeweight;
    const short maxusefuloxen = 4;
    const short minpace = 2;
    const short snowmax = 4000;
    const long maxweighteffect = 125;

    // Credit the distance already traveled before estimating the next day.
    // Stop at the next landmark, even if the wagon could go farther.

    if (MilesToday > MilesToNext)
        MilesToday = MilesToNext;
    TotalMiles += MilesToday * percentTraveled / 100;
    MilesToNext -= MilesToday * percentTraveled / 100;

    // Enough accumulated snow can stop the party altogether.

    snoweffect = snowmax - Accumsnow;
    if (snoweffect < 0)
        snoweffect = 0;

    for (i = 0; i < peoplemax; ++i) {
        if (healthcondition[i] != healthy && healthcondition[i] != dead)
            --health;
    }

    // Only healthy oxen pull the wagon.
    usefuloxen = Oxen;
    if (SickOx)
        --usefuloxen;
    if (usefuloxen > maxusefuloxen)
        usefuloxen = maxusefuloxen;

    if (usefuloxen <= 0) {
        DowngradeWagonCondition(needox, 0);
        milestoday = 0;  // Only the local estimate changes here.
        return;
    }

    // Safe weight uses the full herd, including a sick ox.

    safeweight = Oxen > yokedoxenmax ? 2400 : Oxen * 250;
    weighteffect = safeweight * 100L / GetWagonWeight();
    if (weighteffect > maxweighteffect)
        weighteffect = maxweighteffect;

    steadypacemiles = GetNextLandmark() > fort_laramie ? 12 : 20;

    milesnumerator = (long)usefuloxen * steadypacemiles * (Pace + minpace) *
                     health * snoweffect;
    milesdenominator = (long)maxusefuloxen * minpace * besthealth * snowmax;
    milestoday = milesnumerator / milesdenominator;
    milestoday = milestoday * weighteffect / 100;
    if (milestoday < 1 && snoweffect)
        milestoday = 1;

    if (GetWagonCondition())
        milestoday = 0;
    MilesToday = milestoday;
}

/*
 * USERGAME.CPP, lines 712-777.
 *
 * Advance illness timers and calculate the party's health risk.
 *
 * A higher GroupHealth value means the party is in
 * worse condition. A portion of yesterday's risk
 * carries into today.
 *
 * Recovery, new illness and emergency food decisions are
 * queued as events. Clear the one-day risk adjustment
 * after using it.
 */
void CUserGame::UpdatePartyHealth()
{
    short i;
    short paceeffect = 0;
    short temperatureeffect = 0;
    short clothingeffect = 0;
    short foodeffect;

    short sickpeople = 0;

    // A traveler counts as sick even on the last day of an illness.

    for (i = 0; i < peoplemax; ++i) {
        if (healthcondition[i] != healthy && healthcondition[i] != dead) {
            ++sickpeople;
            if (--healthcounter[i] <= 0) {
                healthcounter[i] = 0;
                SetWellEvent(i);
                healthcondition[i] = healthy;
            }
        }
    }

    // Pace affects health only while the wagon can move.

    if (!RestingDays && !GetWagonCondition()) {
        paceeffect = (Pace + 1) * 2;
        if (Weather >= rainy && Weather <= hail) {
            ++paceeffect;
            if (Weather >= snowy)
                ++paceeffect;
        }
    }

    if (Temperature > warm)
        temperatureeffect = Temperature - warm;
    else if (Temperature < cool)
        temperatureeffect = cool - Temperature;

    if (PeopleCount())
        clothingeffect = 5 - Temperature * 2 - Clothing / PeopleCount();
    if (clothingeffect < 0)
        clothingeffect = 0;

    if (!GetTotalFood())
        foodeffect = 16;
    else
        foodeffect = Rations * 2;

    unknownhealthfactor = (unknownhealthfactor - 1) / 2;
    if (clothingeffect || !GetTotalFood())
        ++unknownhealthfactor;

    GroupHealth = GroupHealth * 9 / 10 + temperatureeffect + clothingeffect +
                  foodeffect + paceeffect + unknownhealthfactor + sickpeople + healthrisk;

    if (GroupHealth > 139 && PeopleCount() > 0) {
        SetEvent(34);  // CSickPerson
        GroupHealth = 139;
    }

    if (GroupHealth > 130 && !GetTotalFood() && GetOxen())
        SetEvent(4);   // CEatAnOx

    healthrisk = 0;
}

/*
 * USERGAME.CPP, lines 792-815.
 *
 * Advance the journey by one day.
 *
 * The travel percentage applies only while the wagon can
 * move. A party resting, delayed or waiting at a crossing
 * still gets a new date.
 *
 * Process the grave check, weather, meals and health before
 * resolving the day's events. Each can affect the state
 * seen by the next step.
 */
void CUserGame::ANewDay(int percentTraveled)
{
    SimTime.NextDay();

    // Rest, delays and river waits share a single countdown.
    if ((WagonCondition & resting) ||
        (WagonCondition & delayed) ||
        (WagonCondition & waiting)) {
        if (--RestingDays == 0) {
            UpgradeWagonCondition(resting);
            UpgradeWagonCondition(delayed);
            UpgradeWagonCondition(waiting);
        }
    } else

        UpdateMiles(percentTraveled);

    if (grave->GraveToday())
        SetEvent(12);
    UpdateWeather();
    UpdateFood();
    UpdatePartyHealth();
    DaysEvents();
}

/*
 * USERGAME.CPP, lines 831-854.
 *
 * Reset the current record for a new departure.
 *
 * Clear the wagon, supplies, party conditions
 * and route history. The starting landmark is
 * Independence. Setup will supply the names,
 * occupation and date.
 *
 * The event bounds come from RNDEVENT. Both endpoints are
 * valid event numbers. Clear any finished messages from
 * the previous trip as well.
 */
void CUserGame::NewGame()
{
    short i;
    signed char *LeftoverMessage;

    WagonCondition = TotalMiles = TotalLandmarks = MilesToday = MilesToNext = 0;
    Rations = Pace = RestingDays = GroupHealth = unknownhealthfactor = healthrisk = 0;
    LastHunt = SickOx = CurrentTalker = Occupation = 0;
    Oxen = SickOx = Clothing = Bullets = Wheels = Axles = Tongues = Food = PerishableFood = 0;
    Money = 0;
    for (i = 0; i < peoplemax; ++i)
        healthcounter[i] = healthcondition[i] = 0;
    for (i = 0; i < 20; ++i)
        Visited[i] = 0;
    NextLandmark = independence;
    for (i = firstevent; i <= lastevent; ++i)
        ClearEvent(i);

    // Clear both message buffers before the next trip.
    LeftoverMessage = usermessage.GetFinishedMessage(firstperson);
    *LeftoverMessage = '\0';
    LeftoverMessage = usermessage.GetFinishedMessage(secondperson);
    *LeftoverMessage = '\0';
}

/*
 * USERGAME.CPP, lines 868-872.
 *
 * Finish the remaining distance to a landmark.
 *
 * Credit the outstanding miles once and leave the route
 * at zero miles to go.
 *
 * UpdateLandmark checks that zero before it
 * commits the current stop and follows the
 * selected branch.
 */
void CUserGame::Arrived()
{
    TotalMiles += MilesToNext;
    MilesToNext = 0;
}

/*
 * USERGAME.CPP, lines 888-919.
 *
 * Prepare the game records and weather table.
 *
 * Existing objects are reused. The reset runs after event
 * setup so the event range is available to NewGame.
 *
 * The game, route and grave can already exist on a restart.
 * Reuse those objects and reset their contents below. The
 * weather table belongs to the application, so it remains
 * available when the first landmark is loaded.
 */

void InitGameData()
{
    randomize();

    if (!usergame) {
        usergame = new CUserGame;
    }
    if (!landmark)
        landmark = new CLandmark;

    if (!grave) {
        grave = new CGrave;
    }
    // The monthly table stays locked until the game shuts down.

    hWeather = LoadResource(Main::hInstance,
        FindResource(Main::hInstance, "WEATHER_1", MAKEINTRESOURCE(1200)));
    lpWeather = (short *)LockResource(hWeather);

    // Install the event table before NewGame clears its entries.

    initevents();

    if (usergame)
        usergame->NewGame();
    if (landmark)
        landmark->InitData(independence);
    if (grave)
        grave->LoadGrave();

    // These objects stay allocated until CleanupGameData.
}

/*
 * USERGAME.CPP, lines 934-951.
 *
 * Release the game, route and grave records.
 *
 * Each pointer is cleared after deletion. The next
 * initialization can use a null pointer to tell that it needs
 * to allocate a fresh record.
 *
 * The event subsystem frees its own data. Release
 * the weather resource by its handle after event
 * processing has ended.
 */
void CleanupGameData()
{
    if (usergame) {
        delete usergame;
        usergame = 0;
    }
    if (landmark) {
        delete landmark;
        landmark = 0;
    }
    if (grave) {
        delete grave;
        grave = 0;
    }

    cleanupevents();
    FreeResource(hWeather);
}
