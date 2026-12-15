// In the separate Borland 5 link, compile this unit with -V1 to emit
// the virtual tables for the classes in RNDEVENT.CPP. The game uses
// -V0 for the method bodies. No instances are created in this file.
#include "evclass.h"

class CDeath : public CRandomEvent {
    friend void pascal SetDrowningEvent(short v);
public:
    CDeath(unsigned int id);
    virtual void SetPending(int state);
    virtual void DoEvent();
private:
    int drownedfolk[peoplemax];
};

// These events add no data members and override only DoEvent.
#define DECLARE_EVENT_CLASS(Name)       \
    class Name : public CRandomEvent {  \
    public:                             \
        Name(unsigned int id);          \
        virtual void DoEvent();         \
    }

DECLARE_EVENT_CLASS(CDeadOx);

class CWellAgain : public CRandomEvent {
    friend void pascal SetWellEvent(short v);
    int people[peoplemax];
public:
    CWellAgain(unsigned int id);
    virtual void SetPending(int state);
    virtual void DoEvent();
};

class CEatAnOx : public CRandomEvent {
    friend class CDeath;
    int oktoask;
public:
    CEatAnOx(unsigned int id);
    virtual void DoEvent();
};

typedef char DeathSize[sizeof(CDeath) == 48 ? 1 : -1];
typedef char WellAgainSize[sizeof(CWellAgain) == 48 ? 1 : -1];
typedef char EatAnOxSize[sizeof(CEatAnOx) == 40 ? 1 : -1];

DECLARE_EVENT_CLASS(CBlizzard);
DECLARE_EVENT_CLASS(CDustStorm);
DECLARE_EVENT_CLASS(CFog);
DECLARE_EVENT_CLASS(CFoundFruit);
DECLARE_EVENT_CLASS(CNoWater);
DECLARE_EVENT_CLASS(CSickOx);
DECLARE_EVENT_CLASS(CGraveSite);
DECLARE_EVENT_CLASS(CThunderstorm);
DECLARE_EVENT_CLASS(CAbandonedWagon);
DECLARE_EVENT_CLASS(CBadWater);
DECLARE_EVENT_CLASS(CBrokenArm);
DECLARE_EVENT_CLASS(CBrokenLeg);
DECLARE_EVENT_CLASS(CBrokenAxle);
DECLARE_EVENT_CLASS(CBrokenTongue);
DECLARE_EVENT_CLASS(CBrokenWheel);
DECLARE_EVENT_CLASS(CHail);
DECLARE_EVENT_CLASS(CImpassableTrail);
DECLARE_EVENT_CLASS(CIndianHelp);
DECLARE_EVENT_CLASS(CLostOx);
DECLARE_EVENT_CLASS(CLostPerson);
DECLARE_EVENT_CLASS(CLostTrail);
DECLARE_EVENT_CLASS(CNoGrass);
DECLARE_EVENT_CLASS(CRoughTrail);
DECLARE_EVENT_CLASS(CSnakeBite);
DECLARE_EVENT_CLASS(CSnowBound);
DECLARE_EVENT_CLASS(CSpoiledMeat);
DECLARE_EVENT_CLASS(CWrongTrail);
DECLARE_EVENT_CLASS(CSickPerson);
DECLARE_EVENT_CLASS(CThief);
DECLARE_EVENT_CLASS(CWagonFire);

#undef DECLARE_EVENT_CLASS
