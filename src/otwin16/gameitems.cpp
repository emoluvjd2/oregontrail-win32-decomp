// USERGAME.H and USERMSG.H accessors in USERMSG.CPP.
#include "module.h"
#include "usergame.h"
#include "usermsg.h"

OTWIN_MODULE_INLINE char *CUserGame::GetName(short person) { return name[person]; }
OTWIN_MODULE_INLINE void CUserMessage::SetSupply(signed char far *sup) { supply = sup; }
OTWIN_MODULE_INLINE short CUserGame::GetClothing() { return Clothing; }
OTWIN_MODULE_INLINE short CUserGame::GetBullets() { return Bullets; }
OTWIN_MODULE_INLINE short CUserGame::GetWheels() { return Wheels; }
OTWIN_MODULE_INLINE short CUserGame::GetAxles() { return Axles; }
OTWIN_MODULE_INLINE short CUserGame::GetTongues() { return Tongues; }

// The first usable replacement clears its wagon problem.
OTWIN_MODULE_INLINE void CUserGame::SetOxen(short oxen)
{
    if ((WagonCondition & needox) && oxen > 0) {
        UpgradeWagonCondition(needox);
        if (GetSickOx()) {
            --oxen;
            SetSickOx(0);
        }
    }
    Oxen = oxen;
}

OTWIN_MODULE_INLINE void CUserGame::SetClothing(short clothing) { Clothing = clothing; }
OTWIN_MODULE_INLINE void CUserGame::SetBullets(short bullets) { Bullets = bullets; }

OTWIN_MODULE_INLINE void CUserGame::SetWheels(short wheels)
{
    if ((WagonCondition & needwheel) && wheels > 0) {
        UpgradeWagonCondition(needwheel);
        --wheels;
    }
    Wheels = wheels;
}

OTWIN_MODULE_INLINE void CUserGame::SetAxles(short axles)
{
    if ((WagonCondition & needaxle) && axles > 0) {
        UpgradeWagonCondition(needaxle);
        --axles;
    }
    Axles = axles;
}

OTWIN_MODULE_INLINE void CUserGame::SetTongues(short tongues)
{
    if ((WagonCondition & needtongue) && tongues > 0) {
        UpgradeWagonCondition(needtongue);
        --tongues;
    }
    Tongues = tongues;
}

OTWIN_MODULE_INLINE short CUserGame::GetFood() { return Food; }
OTWIN_MODULE_INLINE void CUserGame::SetFood(short food) { Food = food; }
OTWIN_MODULE_INLINE long CUserGame::GetMoney() { return Money; }
