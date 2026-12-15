// RNDEVENT.CPP. Load the event records in their original order.
#include <string.h>

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "trail_event_descriptor.h"
#include "trail_event_table.h"

#pragma intrinsic(memset)

inline CDeath::CDeath(unsigned int id) : CRandomEvent(id)
{
    memset(drownedfolk, 0, sizeof drownedfolk);
}

inline CDeadOx::CDeadOx(unsigned int id) : CRandomEvent(id) {}

inline CWellAgain::CWellAgain(unsigned int id) : CRandomEvent(id)
{
    memset(people, 0, sizeof people);
}

inline CEatAnOx::CEatAnOx(unsigned int id) : CRandomEvent(id)
{
    oktoask = 1;
}

inline CBlizzard::CBlizzard(unsigned int id) : CRandomEvent(id) {}

inline CDustStorm::CDustStorm(unsigned int id) : CRandomEvent(id) {}

inline CFog::CFog(unsigned int id) : CRandomEvent(id) {}

inline CFoundFruit::CFoundFruit(unsigned int id) : CRandomEvent(id) {}

inline CNoWater::CNoWater(unsigned int id) : CRandomEvent(id) {}

inline CSickOx::CSickOx(unsigned int id) : CRandomEvent(id) {}

inline CThunderstorm::CThunderstorm(unsigned int id) : CRandomEvent(id) {}

inline CGraveSite::CGraveSite(unsigned int id) : CRandomEvent(id) {}

inline CAbandonedWagon::CAbandonedWagon(unsigned int id) : CRandomEvent(id) {}

inline CBadWater::CBadWater(unsigned int id) : CRandomEvent(id) {}

inline CBrokenArm::CBrokenArm(unsigned int id) : CRandomEvent(id) {}

inline CBrokenLeg::CBrokenLeg(unsigned int id) : CRandomEvent(id) {}

inline CBrokenAxle::CBrokenAxle(unsigned int id) : CRandomEvent(id) {}

inline CBrokenTongue::CBrokenTongue(unsigned int id) : CRandomEvent(id) {}

inline CBrokenWheel::CBrokenWheel(unsigned int id) : CRandomEvent(id) {}

inline CHail::CHail(unsigned int id) : CRandomEvent(id) {}

inline CImpassableTrail::CImpassableTrail(unsigned int id) : CRandomEvent(id) {}

inline CIndianHelp::CIndianHelp(unsigned int id) : CRandomEvent(id) {}

inline CLostOx::CLostOx(unsigned int id) : CRandomEvent(id) {}

inline CLostPerson::CLostPerson(unsigned int id) : CRandomEvent(id) {}

inline CLostTrail::CLostTrail(unsigned int id) : CRandomEvent(id) {}

inline CNoGrass::CNoGrass(unsigned int id) : CRandomEvent(id) {}

inline CRoughTrail::CRoughTrail(unsigned int id) : CRandomEvent(id) {}

inline CSnakeBite::CSnakeBite(unsigned int id) : CRandomEvent(id) {}

inline CSnowBound::CSnowBound(unsigned int id) : CRandomEvent(id) {}

inline CSpoiledMeat::CSpoiledMeat(unsigned int id) : CRandomEvent(id) {}

inline CWrongTrail::CWrongTrail(unsigned int id) : CRandomEvent(id) {}

inline CWagonFire::CWagonFire(unsigned int id) : CRandomEvent(id) {}

inline CThief::CThief(unsigned int id) : CRandomEvent(id) {}

inline CSickPerson::CSickPerson(unsigned int id) : CRandomEvent(id) {}

#pragma optimize("s", off)
#pragma optimize("t", on)

void initevents()
{
    CRandomEvent::events[kPartyDeathEvent] = new CDeath(kPartyDeathEvent);
    CRandomEvent::events[kOxDeathEvent] = new CDeadOx(kOxDeathEvent);
    CRandomEvent::events[kWellAgainEvent] = new CWellAgain(kWellAgainEvent);
    CRandomEvent::events[kEatAnOxEvent] = new CEatAnOx(kEatAnOxEvent);
    CRandomEvent::events[kBlizzardEvent] = new CBlizzard(kBlizzardEvent);
    CRandomEvent::events[kDustStormEvent] = new CDustStorm(kDustStormEvent);
    CRandomEvent::events[kFogEvent] = new CFog(kFogEvent);
    CRandomEvent::events[kFoundFruitEvent] = new CFoundFruit(kFoundFruitEvent);
    CRandomEvent::events[kNoWaterEvent] = new CNoWater(kNoWaterEvent);
    CRandomEvent::events[kSickOxEvent] = new CSickOx(kSickOxEvent);
    // The original installs the grave site before the thunderstorm.
    CRandomEvent::events[kGraveSiteEvent] = new CGraveSite(kGraveSiteEvent);
    CRandomEvent::events[kThunderstormEvent] = new CThunderstorm(kThunderstormEvent);
    CRandomEvent::events[kAbandonedWagonEvent] = new CAbandonedWagon(kAbandonedWagonEvent);
    CRandomEvent::events[kBadWaterEvent] = new CBadWater(kBadWaterEvent);
    CRandomEvent::events[kBrokenArmEvent] = new CBrokenArm(kBrokenArmEvent);
    CRandomEvent::events[kBrokenLegEvent] = new CBrokenLeg(kBrokenLegEvent);
    CRandomEvent::events[kBrokenAxleEvent] = new CBrokenAxle(kBrokenAxleEvent);
    CRandomEvent::events[kBrokenTongueEvent] = new CBrokenTongue(kBrokenTongueEvent);
    CRandomEvent::events[kBrokenWheelEvent] = new CBrokenWheel(kBrokenWheelEvent);
    CRandomEvent::events[kHailEvent] = new CHail(kHailEvent);
    CRandomEvent::events[kImpassableTrailEvent] = new CImpassableTrail(kImpassableTrailEvent);
    CRandomEvent::events[kIndianHelpEvent] = new CIndianHelp(kIndianHelpEvent);
    CRandomEvent::events[kLostOxEvent] = new CLostOx(kLostOxEvent);
    CRandomEvent::events[kLostPersonEvent] = new CLostPerson(kLostPersonEvent);
    CRandomEvent::events[kLostTrailEvent] = new CLostTrail(kLostTrailEvent);
    CRandomEvent::events[kNoGrassEvent] = new CNoGrass(kNoGrassEvent);
    CRandomEvent::events[kRoughTrailEvent] = new CRoughTrail(kRoughTrailEvent);
    CRandomEvent::events[kSnakeBiteEvent] = new CSnakeBite(kSnakeBiteEvent);
    CRandomEvent::events[kSnowBoundEvent] = new CSnowBound(kSnowBoundEvent);
    CRandomEvent::events[kSpoiledMeatEvent] = new CSpoiledMeat(kSpoiledMeatEvent);
    CRandomEvent::events[kWrongTrailEvent] = new CWrongTrail(kWrongTrailEvent);
    CRandomEvent::events[kSickPersonEvent] = new CSickPerson(kSickPersonEvent);
    CRandomEvent::events[kThiefEvent] = new CThief(kThiefEvent);
    CRandomEvent::events[kWagonFireEvent] = new CWagonFire(kWagonFireEvent);
}

#pragma optimize("", on)
