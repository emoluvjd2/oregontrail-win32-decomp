#include "module.h"

// USERGAME.H, lines 506-509.
OTWIN_MODULE_INLINE short CUserGame::GetHealthCondition(short person)
{
    return healthcondition[person];
}

// USERGAME.H, lines 500-503.
OTWIN_MODULE_INLINE void CUserGame::SetName(short person, signed char *newname)
{
    strncpy(name[person], (const char *)newname, sizeof name[person]);
}

// These LANDMARK.H members were emitted with USERGAME.CPP.
OTWIN_MODULE_INLINE short CLandmark::GetNextLandmark(short which)
{
    if (which == 0)
        return nextlandmark;
    else
        return alt_nextlandmark;
}

OTWIN_MODULE_INLINE short CLandmark::GetDistance(short which)
{
    if (which == 0)
        return dist;
    else
        return alt_dist;
}

OTWIN_MODULE_INLINE short CLandmark::GetZone() { return weatherzone; }
OTWIN_MODULE_INLINE short CSimTime::GetMonth() { return month; }
OTWIN_MODULE_INLINE short CUserGame::GetRations() { return Rations; }

// booboo is a bit mask of wagon problems.
OTWIN_MODULE_INLINE void CUserGame::DowngradeWagonCondition(short booboo, short days)
{
    RestingDays += days;
    WagonCondition |= booboo;
}

OTWIN_MODULE_INLINE short CUserGame::GetNextLandmark() { return NextLandmark; }
OTWIN_MODULE_INLINE short CUserGame::GetWagonCondition() { return WagonCondition; }
OTWIN_MODULE_INLINE short CUserGame::GetTotalFood() { return Food + PerishableFood; }
OTWIN_MODULE_INLINE short CUserGame::GetOxen() { return Oxen; }

OTWIN_MODULE_INLINE void CUserGame::UpgradeWagonCondition(short booboo)
{
    if (WagonCondition & booboo)
        WagonCondition ^= booboo;
}

// USERMSG.H, lines 73-80.
OTWIN_MODULE_INLINE signed char *CUserMessage::GetFinishedMessage(short which)
{
    if (which == secondperson)
        return message2ndPerson;
    else
        return message1stPerson;
}
