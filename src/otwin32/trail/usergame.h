#ifndef OTWIN_USERGAME_H
#define OTWIN_USERGAME_H

#include "simtime.h"
#pragma pack(push, 4)

// USERGAME.H. Needed replacements and delays recorded in WagonCondition.
const int needox = 1, needwheel = 2, needaxle = 4, needtongue = 8;
const int delayed = 32, waiting = 64;

// USERGAME.H. The saved record is byte-packed on Win16 (341 bytes).
// Win95 aligns the words after the signature, occupation and names (344 bytes).
class CUserGame {
public:
    char mecc[5], productname[64], version[10];
    short Weather;
    short Temperature;
    short Accumrain;
    short Accumsnow;
    short CurrentTalker;
    short WagonCondition;
    short TotalMiles;
    short TotalLandmarks;
    short Visited[20];
    short MilesToday;
    short MilesToNext;
    short LastHunt;
    short NextLandmark;
    short Rations;
    short Pace;
    short RestingDays;
    short Oxen;
    short SickOx;
    short Clothing;
    short Bullets;
    short Wheels;
    short Axles;
    short Tongues;
    short Food;
    short PerishableFood;
    long Money;
    short Occupation;
    char OccupationWord[15];
    short GroupHealth;
    char name[5][15];
    short healthcounter[5];
    short healthcondition[5];
    short unknownhealthfactor;
    short healthrisk;
    CSimTime SimTime;
    CSimTime LogTime;

    static CUserGame* usergame;

public:
    CUserGame();
    short PeopleCount();
    int GameOK();
    short GetWagonWeight() const;
    unsigned int GetWagonWeightStr() const;
    short GetVictim();
    void InitMonth(short m);
    void InitOccupation(short occ);
    void UpdateWeather();
    void UpdateFood();
    void UpdateMiles(int percentTraveled);
    void UpdatePartyHealth();
    void Arrived();
    void NewGame();
    void ANewDay(int percentTraveled);
    void UpdateLandmark(short branch);
    void InitNames();

    void DowngradeWagonCondition(short booboo, short days = 0)
    {
        RestingDays += days;
        WagonCondition |= booboo;
    }

    short GetTemperature() const { return Temperature; }
    short GetOccupation() const { return Occupation; }
    short GetLastHunt() const { return LastHunt; }
    short MilesToNextLandmark() const { return MilesToNext; }
    short GetHealthCounter(short person) const { return healthcounter[person]; }
    void SetHealthCounter(short person, short hc) { healthcounter[person] = hc; }
    void SetGroupHealth(short gh) { GroupHealth = gh; }
    void SetHealthRisk(short hr) { healthrisk = hr; }
    short GetGroupHealth() const { return GroupHealth; }
    void SetWeather(short w) { Weather = w; }
    void SetPace(short pace) { Pace = pace; }
    void SetRations(short rations) { Rations = rations; }
    void SetAccumrain(short rain) { Accumrain = rain; }
    void SetAccumsnow(short snow) { Accumsnow = snow; }
    short GetWeather() const { return Weather; }
    short* GetTripHistory() { return Visited; }
    short GetTotalLandmarks() const { return TotalLandmarks; }
    short GetAccumsnow() const { return Accumsnow; }
    short GetAccumrain() const { return Accumrain; }
    short GetRestingDays() const { return RestingDays; }
    short GetWagonCondition() const { return WagonCondition; }
    short GetPace() const { return Pace; }
    short GetRations() const { return Rations; }
    short GetMilesToday() const { return MilesToday; }
    short GetNextLandmark() const { return NextLandmark; }

    const char* GetName(short person) const { return name[person]; }

    short GetSickOx() const { return SickOx; }
    void SetSickOx(int sickox) { SickOx = sickox; }
    short GetOxen() const { return Oxen; }
    void SetOxen(short oxen)
    {
        if ((WagonCondition & needox) && oxen > 0) {
            UpgradeWagonCondition(needox);
            if (GetSickOx() != 0) {
                --oxen;
                SetSickOx(0);
            }
        }
        Oxen = oxen;
    }
    short GetClothing() const { return Clothing; }
    void SetClothing(short clothing)
    {
        Clothing = clothing;
    }
    short GetBullets() const { return Bullets; }
    void SetBullets(short bullets)
    {
        Bullets = bullets;
    }
    short GetWheels() const { return Wheels; }
    void SetWheels(short wheels)
    {
        if ((WagonCondition & needwheel) && wheels > 0) {
            UpgradeWagonCondition(needwheel);
            --wheels;
        }
        Wheels = wheels;
    }
    short GetAxles() const { return Axles; }
    void SetAxles(short axles)
    {
        if ((WagonCondition & needaxle) && axles > 0) {
            UpgradeWagonCondition(needaxle);
            --axles;
        }
        Axles = axles;
    }
    short GetTongues() const { return Tongues; }
    void SetTongues(short tongues)
    {
        if ((WagonCondition & needtongue) && tongues > 0) {
            UpgradeWagonCondition(needtongue);
            --tongues;
        }
        Tongues = tongues;
    }
    short GetFood() const { return Food; }
    void SetFood(short food)
    {
        Food = food;
    }
    long GetMoney() const { return Money; }
    void SetMoney(long cents)
    {
        Money = cents;
    }
    short GetTotalFood() const { return Food + PerishableFood; }
    short GetPerishableFood() const { return PerishableFood; }
    void SetPerishableFood(short pounds)
    {
        if (pounds + Food > 2000) {
            PerishableFood = 2000 - Food;
        } else {
            PerishableFood = pounds;
        }
    }
    enum { kDead = 15 };
    short GetHealthCondition(short person) const { return healthcondition[person]; }
    void SetHealthCondition(short person, short hc) { healthcondition[person] = hc; }
    void UpgradeWagonCondition(short booboo)
    {
        if (WagonCondition & booboo) {
            WagonCondition ^= booboo;
        }
    }

    unsigned int GetGroupHealthID() const { return GroupHealth / 35; }
    short GetTotalMiles() const { return TotalMiles; }
    void SetLastHunt(short miles) { LastHunt = miles; }
};

#pragma pack(pop)

#endif
