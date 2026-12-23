#ifndef OTWIN16_USERGAME_H
#define OTWIN16_USERGAME_H

#include <string.h>

extern long basecosts[];  // Prices in cents.

extern "C" void InitGameData();
extern "C" void CleanupGameData();

// The saved game starts with the packed CUserGame record, followed by the
// journal. Windows 95 aligns some fields differently. The leader occupies
// slot zero of five. A death leaves the other names at their old indices.
// Counts used for purchases have different units from the stored quantities.
// The store sells boxes of twenty bullets, but Bullets counts rounds.
// Preserved and perishable food share the wagon limit. They contribute
// equally to wagon weight and are consumed in different order.
//
// GetWagonWeight adds the wagon itself and the supplies in pounds.
// Only complete boxes count toward ammunition weight. The number of
// usable oxen affects speed separately from the weight calculation.
//
// Each name has room for the terminating zero. The save file
// contains the full fixed-size buffer for every party member.
const int namelength = 15;

const int emptywagonweight = 500;
const int clothesweight = 3;
const int boxbulletsweight = 2;
const int wheelweight = 40;
const int axleweight = 70;
const int tongueweight = 50;

const int clothesmax = 50;
const int bulletsmax = 2000;
const int oxenmax = 20;
const int yokedoxenmax = 8;
const int wheelmax = 3;
const int axlemax = 3;
const int tonguemax = 3;
const int foodmax = 2000;
const int peoplemax = 5;
// A missing part, a rest and a delay can set different bits at once.
const int wagonOK = 0;
const int needox = 1;
const int needwheel = 2;
const int needaxle = 4;
const int needtongue = 8;
const int resting = 16;
const int delayed = 32;
const int waiting = 64;

// Months index both the resource strings and the weather table.
const int january = 0;
const int february = 1;
const int march = 2;
const int april = 3;
const int may = 4;
const int june = 5;
const int july = 6;
const int august = 7;
const int september = 8;
const int october = 9;
const int november = 10;
const int december = 11;

// Month numbers serve as both string IDs and table indices. For example,
// FormatDate loads the name of March from string 2. The same value picks
// the third weather entry in the current zone and the third row of animal
// frequencies at the next landmark.
//
// InitMonth starts on day 1 of 1848. The departure dialog offers March
// through August. The journal starts in January so the first entry will
// always need a date heading.
//
// The month lengths live in a single table in USERGAME.CPP. NextDay
// advances the day first and looks up the limit for the current month.
// The initial table gives February 28 days even though 1848 is a leap
// year. The party normally departs after February. At the end of each
// December the game sets February to 29 if the new year is divisible by four,
// or 28 otherwise. That change applies to every CSimTime in the game.
//
// The journal compares the formatted strings to decide when to print
// another heading. When the day changes, AddEntry copies SimTime to
// LogTime before writing the heading. Later entries can omit the date.
//
// The final journal message can refer to tomorrow. FillInMessage
// advances a local copy of SimTime for that text, leaving the party's
// actual travel date unchanged.
class CSimTime {
    char DateString[20];
    short year, month, day;

public:
    char *GetDate();
    short GetMonth();
    void FormatDate();
    void NextDay();
    void InitMonth(short m);
};
// CSimTime occupies 26 bytes in the Win16 build.

// The date string is owned by the calendar and changes with the day.
inline char *CSimTime::GetDate()
{
    return DateString;
}

// The same month index selects a name and a weather table column.
inline short CSimTime::GetMonth()
{
    return month;
}


// LOADSAVE.CPP writes this record as a single block. Byte ranges in
// the Windows 3.1 save file are inclusive.
//
//     0-78    Company, product and version strings
//    79-86    Weather, temperature, accumulated rain and snow
//    87-148   Talker, wagon status, route history and travel settings
//   149-170   Oxen, supplies and the four-byte cash balance in cents
//   171-187   Occupation and its display name
//   188-288   Group health, party names and individual health records
//   289-314   SimTime, the current trail date
//   315-340   LogTime, the journal date
//
// The journal follows at byte 341, including its terminating zero.
// SaveGame reads it from the open edit control or from hLogEntries.
// The window and memory handles remain in LogClass.
class CUserGame {
    // The constructor sets the three strings checked by GameOK.
    char mecc[5];
    char productname[64];
    char version[10];

    // Current conditions and the running totals used on later days.
    short Weather;
    short Temperature;
    short Accumrain;
    short Accumsnow;
    short CurrentTalker;
    short WagonCondition;

    // Visited stores earlier stops in travel order. NextLandmark is
    // the destination of the current leg, even on a branching route.
    short TotalMiles, TotalLandmarks;
    short Visited[20];
    short MilesToday, MilesToNext;
    short LastHunt, NextLandmark;
    short Rations;
    short Pace;
    short RestingDays;

    // Inventory quantities except for cash occupy two bytes each.
    short Oxen, SickOx;
    short Clothing, Bullets, Wheels, Axles, Tongues;
    short Food, PerishableFood;
    long Money;

    short Occupation;
    char OccupationWord[15];

    short GroupHealth;
    char name[5][15];
    short healthcounter[5];
    short healthcondition[5];
    // The unknownhealthfactor penalty carries over from earlier days.
    // Events contribute a separate one-day risk.
    short unknownhealthfactor, healthrisk;

    void UpdateFood();
    void UpdateWeather();
    void UpdatePartyHealth();

public:
    // SimTime tracks travel. LogTime records the date of the last journal entry.
    CSimTime SimTime;
    CSimTime LogTime;

    CUserGame();

    // LoadGame restores the next landmark before checking the signature.
    // GameOK checks both names and accepts a version string that sorts
    // before or equal to GameFormatVersion.
    int GameOK();

    // A March departure can start with snow on the ground and clear skies.
    void InitMonth(short m);
    void ANewDay(int percentTraveled);

    // The weight in pounds determines which of four labels to show.
    short GetWagonWeight();
    unsigned int GetWagonWeightStr();

    // Events select the leader only when no companions survive.
    short GetVictim();
    void InitNames();
    short PeopleCount();

    void UpdateLandmark(short branch);
    void UpdateMiles(int percentTraveled);
    void NewGame();
    void Arrived();

    short GetWagonCondition();
    short GetWeather();
    short GetTemperature();
    short GetAccumrain();
    short GetAccumsnow();

    inline short GetCurrentTalker();
    inline void SetNextTalker();

    short GetLastHunt();
    short MilesToNextLandmark();
    short GetMilesToday();
    short GetLastLandmark();
    short GetNextLandmark();

    short GetPace();
    short GetRations();
    short GetRestingDays();

    short GetTotalLandmarks();
    short *GetTripHistory();
    short GetTotalMiles();

    short GetAxles();
    short GetBullets();
    short GetClothing();
    short GetFood();
    long GetMoney();
    short GetOxen();
    short GetPerishableFood();
    short GetSickOx();
    short GetTongues();
    short GetTotalFood();
    short GetWheels();

    char *GetName(short person);
    void SetName(short person, signed char *newname);
    short GetOccupation();
    unsigned int GetOccupationName();

    unsigned int GetGroupHealthID();
    unsigned int GetHealthWord(short person);
    short GetHealthCondition(short person);
    short GetHealthCounter(short person);
    inline void InitHealthVars();  // Declaration only on the CD.

    // The original parameter name booboo refers to a wagon condition bit.
    void DowngradeWagonCondition(short booboo, short days);
    void UpgradeWagonCondition(short booboo);

    void SetAccumrain(short rain);
    void SetAccumsnow(short snow);
    inline void SetMilesToday(short);  // Declaration only.
    void SetLastHunt(short miles);
    void SetPace(short pace);
    void SetRations(short rations);
    inline void SetTotalMiles(short);  // Declaration only.

    // All supply setters take the new quantity after the transaction.
    void SetAxles(short axles);
    void SetBullets(short bullets);
    void SetClothing(short clothing);
    void SetFood(short food);
    void SetMoney(long cents);
    void SetOxen(short oxen);
    void SetPerishableFood(short pounds);
    void SetSickOx(int sickox);
    void SetTongues(short tongues);
    void SetWheels(short wheels);

    // InitOccupation also sets the initial cash balance.
    void InitOccupation(short occ);
    short GetGroupHealth();
    void SetGroupHealth(short gh);
    void SetHealthCondition(short person, short hc);
    void SetHealthCounter(short person, short hc);
    void SetHealthRisk(short hr);

    // The CD records the four-argument overload without a linked body.
    inline void SetWeather(short, short, short, short);
    void SetWeather(short w);
};

// The journal begins immediately after the 341-byte game record.

// Wagon and party condition are stored in the saved game.
inline short CUserGame::GetWagonCondition()
{
    return WagonCondition;
}

// Storm events can override the condition selected by UpdateWeather.
inline short CUserGame::GetWeather()
{
    return Weather;
}

// The thermometer and the clothing check both use this temperature band.
inline short CUserGame::GetTemperature()
{
    return Temperature;
}

// River depth, width and crossing difficulty all depend on recent rain.
inline short CUserGame::GetAccumrain()
{
    return Accumrain;
}

// Snow on the ground reduces the mileage estimate until it melts.
inline short CUserGame::GetAccumsnow()
{
    return Accumsnow;
}

// A trail leg has a destination, a distance and a local speaker.
// UpdateLandmark starts a leg when the distance to the old stop
// reaches zero. It picks a CurrentTalker and records the old stop
// in Visited before looking up the next branch.
//
// The CD lists GetCurrentTalker and SetNextTalker in CUserGame.
// Neither has a linked body. The travel window keeps a separate
// curTalker index, starts it at zero on setup and advances it
// after each conversation. The saved CurrentTalker still occupies
// its original place between Accumsnow and WagonCondition.
//
// The route display estimates progress between daily updates.
// MilesToNext counts down from the previous stop. Arrived adds
// any distance left on that leg to TotalMiles and sets MilesToNext
// to zero before the party chooses the next branch.
inline short CUserGame::MilesToNextLandmark()
{
    return MilesToNext;
}

// UpdateMiles credits the fraction traveled before estimating the next day.
inline short CUserGame::GetMilesToday()
{
    return MilesToday;
}

// The returned pointer refers to the party record itself.
inline char *CUserGame::GetName(short person)
{
    return name[person];
}

// A grave needs both endpoints. Before departure the prior stop is zero.
inline short CUserGame::GetLastLandmark()
{
    short lm = 0;
    if (TotalLandmarks)
        lm = Visited[TotalLandmarks - 1];
    return lm;
}

// Route history and the next destination are separate parts of a save.

// The map uses the destination when a branch has already been chosen.
inline short CUserGame::GetNextLandmark()
{
    return NextLandmark;
}

// Steady, strenuous and grueling are numbered from zero.
inline short CUserGame::GetPace()
{
    return Pace;
}

// The daily allowance in pounds per survivor is three minus this setting.
inline short CUserGame::GetRations()
{
    return Rations;
}

inline short CUserGame::GetRestingDays()
{
    return RestingDays;
}

// The score and the wagon weight include both kinds of food.
inline short CUserGame::GetTotalFood()
{
    return Food + PerishableFood;
}

// The trail display adds partial progress to the miles already credited.
inline short CUserGame::GetTotalMiles()
{
    return TotalMiles;
}

// Only this many entries at the start of Visited are in use.
inline short CUserGame::GetTotalLandmarks()
{
    return TotalLandmarks;
}

// The map copies the route in the order the party traveled it.
inline short *CUserGame::GetTripHistory()
{
    return Visited;
}

// Installed parts have already been deducted from the spare counts.
inline short CUserGame::GetAxles()
{
    return Axles;
}

// The store converts boxes to individual units when a purchase is made.
inline short CUserGame::GetBullets()
{
    return Bullets;
}

// A river guide accepts sets of clothing as payment.
inline short CUserGame::GetClothing()
{
    return Clothing;
}

// The preserved supply covers a shortfall when fresh meat runs out.
inline short CUserGame::GetFood()
{
    return Food;
}

// A four-byte balance keeps the full starting stake in cents.
inline long CUserGame::GetMoney()
{
    return Money;
}

// The herd count includes an ox that is too sick to pull.
inline short CUserGame::GetOxen()
{
    return Oxen;
}

// The spoilage event draws only from the fresh supply.
inline short CUserGame::GetPerishableFood()
{
    return PerishableFood;
}

// A nonzero flag reduces the number of working oxen by one.
inline short CUserGame::GetSickOx()
{
    return SickOx;
}

// A spare tongue contributes 50 pounds to the wagon weight.
inline short CUserGame::GetTongues()
{
    return Tongues;
}

// The store allows at most three spare wheels.
inline short CUserGame::GetWheels()
{
    return Wheels;
}

// Random events and the final score use the occupation number.
inline short CUserGame::GetOccupation()
{
    return Occupation;
}

// The occupation strings begin at resource 160.
inline unsigned int CUserGame::GetOccupationName()
{
    return 0xa0 + Occupation;
}

// Use a personal condition when present, otherwise show group health.
inline unsigned int CUserGame::GetHealthWord(short person)
{
    if (healthcondition[person])
        return 0xc0 + healthcondition[person];
    return 0xb0 + GetGroupHealthID();
}

// The five party records use the same slot numbers throughout a
// journey. InitNames draws five distinct names, then replaces the
// leader's name with USERNAME. The player can edit the names before
// leaving Independence.
//
// Each save contains the full name array. Each 15-byte row has
// room for a 14-character name and its terminator. The call to
// strncpy zeroes the unused bytes of short names. A longer source
// can fill the row without a terminating zero.
inline void CUserGame::SetName(short person, signed char *newname)
{
    strncpy(name[person], (const char *)newname, sizeof name[person]);
}

// PeopleCount includes sick and injured travelers and skips the dead.
inline short CUserGame::GetHealthCondition(short person)
{
    return healthcondition[person];
}

// A new injury can extend an existing recovery period.
inline short CUserGame::GetHealthCounter(short person)
{
    return healthcounter[person];
}

// Health descriptions change every 35 points. UpdatePartyHealth caps
// the score at 139 after scheduling a sickness, so a living party
// normally falls into one of four bands.
inline unsigned int CUserGame::GetGroupHealthID()
{
    return GroupHealth / 35;
}

// Waiting, resting and travel delays share a countdown. A new delay
// adds its days even if the corresponding condition bit is already set.
inline void CUserGame::DowngradeWagonCondition(short booboo, short days)
{
    RestingDays += days;
    WagonCondition |= booboo;
}

// Clearing a repaired part leaves any other wagon problems in effect.
inline void CUserGame::UpgradeWagonCondition(short booboo)
{
    if (WagonCondition & booboo)
        WagonCondition ^= booboo;
}

inline void CUserGame::SetAccumrain(short rain)
{
    Accumrain = rain;
}

// A blizzard adds 800 to the snow already on the ground.
inline void CUserGame::SetAccumsnow(short snow)
{
    Accumsnow = snow;
}

// The results dialog records the current mile mark after a successful
// hunt, even when the wagon has no room for the food.
inline void CUserGame::SetLastHunt(short miles)
{
    LastHunt = miles;
}

// AnimalChance uses the distance traveled since this mark.
inline short CUserGame::GetLastHunt()
{
    return LastHunt;
}

// The travel window offers three choices each for pace and rations.
// Each choice takes effect in the daily calculations. A faster pace
// raises the mileage estimate and puts more strain on the party.
//
// The saved record holds those settings as indices. NewGame starts
// with steady travel and filling rations, both numbered zero.
inline void CUserGame::SetPace(short pace)
{
    Pace = pace;
}

// Smaller portions conserve food and increase the daily health penalty.
inline void CUserGame::SetRations(short rations)
{
    Rations = rations;
}

// The store, trading and random events all update the wagon through
// these setters. A replacement axle, tongue or wheel goes straight
// onto a disabled wagon before any surplus becomes a spare.
//
// For example, buying two axles when needaxle is set repairs the
// wagon and leaves one spare. If the party already had a working
// axle, both purchases would go into the spare supply.
inline void CUserGame::SetAxles(short axles)
{
    if ((WagonCondition & needaxle) && axles > 0) {
        UpgradeWagonCondition(needaxle);
        --axles;
    }
    Axles = axles;
}

// The score screen counts complete scoring groups and drops the remainder.
inline void CUserGame::SetBullets(short bullets)
{
    Bullets = bullets;
}

// UpdatePartyHealth divides the available sets among surviving travelers.
inline void CUserGame::SetClothing(short clothing)
{
    Clothing = clothing;
}

// Preserved food has priority when the two supplies reach capacity.
inline void CUserGame::SetFood(short food)
{
    Food = food;
}

// Supply lists count whole dollars, so callers convert to cents first.
inline void CUserGame::SetMoney(long cents)
{
    Money = cents;
}

// A new ox clears needox whenever the herd count is positive.
inline void CUserGame::SetOxen(short oxen)
{
    if ((WagonCondition & needox) && oxen > 0) {
        UpgradeWagonCondition(needox);
        if (GetSickOx()) {
            // The incoming total still includes the sick ox.
            --oxen;
            SetSickOx(0);
        }
    }
    Oxen = oxen;
}

// Only the remaining capacity is available for fresh meat.
inline void CUserGame::SetPerishableFood(short pounds)
{
    if (Food + pounds > foodmax)
        PerishableFood = foodmax - Food;
    else
        PerishableFood = pounds;
}

// A sick animal can prevent departure if it is the only ox.
inline void CUserGame::SetSickOx(int sickox)
{
    SickOx = sickox;
}

// Use the first available tongue to reconnect a stranded wagon.
inline void CUserGame::SetTongues(short tongues)
{
    if ((WagonCondition & needtongue) && tongues > 0) {
        UpgradeWagonCondition(needtongue);
        --tongues;
    }
    Tongues = tongues;
}

// A replacement wheel clears only the missing-wheel condition.
inline void CUserGame::SetWheels(short wheels)
{
    if ((WagonCondition & needwheel) && wheels > 0) {
        UpgradeWagonCondition(needwheel);
        --wheels;
    }
    Wheels = wheels;
}

// A death from illness can reduce a higher group score to 105.
inline void CUserGame::SetGroupHealth(short gh)
{
    GroupHealth = gh;
}

// Higher scores represent worse health.
inline short CUserGame::GetGroupHealth()
{
    return GroupHealth;
}

inline void CUserGame::SetHealthCondition(short person, short hc)
{
    healthcondition[person] = hc;
}

// A recovery event is due when the daily decrement reaches zero.
inline void CUserGame::SetHealthCounter(short person, short hc)
{
    healthcounter[person] = hc;
}

// UpdatePartyHealth applies this contribution once and clears it.
inline void CUserGame::SetHealthRisk(short hr)
{
    healthrisk = hr;
}

// This overload changes the displayed condition without altering temperature.
inline void CUserGame::SetWeather(short w)
{
    Weather = w;
}

// USERGAME.CPP owns the party record shared by the application windows.
extern CUserGame *usergame;

#endif
