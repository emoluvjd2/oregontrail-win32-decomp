// USERGAME.H. Remaining USERMSG.CPP accessors in CD symbol order.
#include "module.h"
#include "usergame.h"

OTWIN_MODULE_INLINE void CUserGame::SetMoney(long cents) { Money = cents; }
OTWIN_MODULE_INLINE short CUserGame::GetPerishableFood() { return PerishableFood; }

OTWIN_MODULE_INLINE void CUserGame::SetPerishableFood(short pounds)
{
    if (Food + pounds > foodmax)
        PerishableFood = foodmax - Food;
    else
        PerishableFood = pounds;
}

OTWIN_MODULE_INLINE void CUserGame::SetHealthCondition(short person, short hc)
{
    healthcondition[person] = hc;
}

OTWIN_MODULE_INLINE char *CSimTime::GetDate() { return DateString; }
OTWIN_MODULE_INLINE short CUserGame::GetSickOx() { return SickOx; }
OTWIN_MODULE_INLINE void CUserGame::SetSickOx(int sickox) { SickOx = sickox; }
