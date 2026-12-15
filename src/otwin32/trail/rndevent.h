#ifndef OTWIN_RNDEVENT_H
#define OTWIN_RNDEVENT_H

#include "trail_event_context_source.h"

// RNDEVENT.CPP. The 34 classes follow the event IDs in the resource DLL.
#pragma pack(push, 1)
struct CDeath : CRandomEvent {
    int drownedfolk[5];
    CDeath(unsigned int id);
    virtual void SetPending(int state);
    virtual void DoEvent();
};

struct CDeadOx : CRandomEvent {
    CDeadOx(unsigned int id);
    virtual void DoEvent();
};

struct CWellAgain : CRandomEvent {
    int people[5];
    CWellAgain(unsigned int id);
    virtual void SetPending(int state);
    virtual void DoEvent();
};

struct CEatAnOx : CRandomEvent {
    int oktoask;
    CEatAnOx(unsigned int id);
    virtual void DoEvent();
};

struct CBlizzard : CRandomEvent {
    CBlizzard(unsigned int id);
    virtual void DoEvent();
};

struct CDustStorm : CRandomEvent {
    CDustStorm(unsigned int id);
    virtual void DoEvent();
};

struct CFog : CRandomEvent {
    CFog(unsigned int id);
    virtual void DoEvent();
};

struct CFoundFruit : CRandomEvent {
    CFoundFruit(unsigned int id);
    virtual void DoEvent();
};

struct CNoWater : CRandomEvent {
    CNoWater(unsigned int id);
    virtual void DoEvent();
};

struct CSickOx : CRandomEvent {
    CSickOx(unsigned int id);
    virtual void DoEvent();
};

struct CThunderstorm : CRandomEvent {
    CThunderstorm(unsigned int id);
    virtual void DoEvent();
};

struct CGraveSite : CRandomEvent {
    CGraveSite(unsigned int id);
    virtual void DoEvent();
};

struct CAbandonedWagon : CRandomEvent {
    CAbandonedWagon(unsigned int id);
    virtual void DoEvent();
};

struct CBadWater : CRandomEvent {
    CBadWater(unsigned int id);
    virtual void DoEvent();
};

struct CBrokenArm : CRandomEvent {
    CBrokenArm(unsigned int id);
    virtual void DoEvent();
};

struct CBrokenLeg : CRandomEvent {
    CBrokenLeg(unsigned int id);
    virtual void DoEvent();
};

struct CBrokenAxle : CRandomEvent {
    CBrokenAxle(unsigned int id);
    virtual void DoEvent();
};

struct CBrokenTongue : CRandomEvent {
    CBrokenTongue(unsigned int id);
    virtual void DoEvent();
};

struct CBrokenWheel : CRandomEvent {
    CBrokenWheel(unsigned int id);
    virtual void DoEvent();
};

struct CHail : CRandomEvent {
    CHail(unsigned int id);
    virtual void DoEvent();
};

struct CImpassableTrail : CRandomEvent {
    CImpassableTrail(unsigned int id);
    virtual void DoEvent();
};

struct CIndianHelp : CRandomEvent {
    CIndianHelp(unsigned int id);
    virtual void DoEvent();
};

struct CLostOx : CRandomEvent {
    CLostOx(unsigned int id);
    virtual void DoEvent();
};

struct CLostPerson : CRandomEvent {
    CLostPerson(unsigned int id);
    virtual void DoEvent();
};

struct CLostTrail : CRandomEvent {
    CLostTrail(unsigned int id);
    virtual void DoEvent();
};

struct CNoGrass : CRandomEvent {
    CNoGrass(unsigned int id);
    virtual void DoEvent();
};

struct CRoughTrail : CRandomEvent {
    CRoughTrail(unsigned int id);
    virtual void DoEvent();
};

struct CSnakeBite : CRandomEvent {
    CSnakeBite(unsigned int id);
    virtual void DoEvent();
};

struct CSnowBound : CRandomEvent {
    CSnowBound(unsigned int id);
    virtual void DoEvent();
};

struct CSpoiledMeat : CRandomEvent {
    CSpoiledMeat(unsigned int id);
    virtual void DoEvent();
};

struct CWrongTrail : CRandomEvent {
    CWrongTrail(unsigned int id);
    virtual void DoEvent();
};

struct CWagonFire : CRandomEvent {
    CWagonFire(unsigned int id);
    virtual void DoEvent();
};

struct CThief : CRandomEvent {
    CThief(unsigned int id);
    virtual void DoEvent();
};

struct CSickPerson : CRandomEvent {
    CSickPerson(unsigned int id);
    virtual void DoEvent();
};

#pragma pack(pop)

typedef char DeathSize[sizeof(CDeath) == 62 ? 1 : -1];
typedef char WellAgainSize[sizeof(CWellAgain) == 62 ? 1 : -1];
typedef char EatAnOxSize[sizeof(CEatAnOx) == 46 ? 1 : -1];
#endif
