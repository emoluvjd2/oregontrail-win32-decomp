// Separate object build only. The main module defines its event
// accessors and constructors inline where they occur in RNDEVENT.CPP.

// The separate object also owns the party and weather accessors.
short CUserGame::GetRestingDays() { return RestingDays; }
void CUserGame::SetWeather(short w) { Weather = w; }
void CUserGame::SetAccumsnow(short snow) { Accumsnow = snow; }

// Lines 275-281. Death is still reported when nobody survives.
void CRandomEvent::TellTheUser()
{
    if (Game::usergame->PeopleCount() > 0 || eventID == kPartyDeathEvent)
        SendMessage(mainwind, 0x477, eventID, (long)&Events::currentevent);
}

void CUserGame::SetHealthRisk(short hr) { healthrisk = hr; }
short CUserGame::GetOccupation() { return Occupation; }
short CUserGame::GetAccumrain() { return Accumrain; }
void CUserGame::SetAccumrain(short rain) { Accumrain = rain; }

// USERGAME.H, lines 512-515 and 688-691.
short CUserGame::GetHealthCounter(short person) { return healthcounter[person]; }
void CUserGame::SetHealthCounter(short person, short hc) { healthcounter[person] = hc; }

short CUserGame::MilesToNextLandmark() { return MilesToNext; }
short CLandmark::GetLandmarkType() { return landmarktype; }
short CUserGame::GetGroupHealth() { return GroupHealth; }
void CUserGame::SetGroupHealth(short gh) { GroupHealth = gh; }

#pragma option -3
// Lines 304-1276. Derived events pass their resource IDs to the base constructor.
CDeath::CDeath(unsigned int id) : CRandomEvent(id)
{
    memset(drownedfolk, 0, sizeof drownedfolk);
}

CDeadOx::CDeadOx(unsigned int id) : CRandomEvent(id) {}

CWellAgain::CWellAgain(unsigned int id) : CRandomEvent(id)
{
    memset(people, 0, sizeof people);
}

CEatAnOx::CEatAnOx(unsigned int id) : CRandomEvent(id)
{
    oktoask = 1;
}

CBlizzard::CBlizzard(unsigned int id) : CRandomEvent(id) {}
CDustStorm::CDustStorm(unsigned int id) : CRandomEvent(id) {}
CFog::CFog(unsigned int id) : CRandomEvent(id) {}
CFoundFruit::CFoundFruit(unsigned int id) : CRandomEvent(id) {}
CNoWater::CNoWater(unsigned int id) : CRandomEvent(id) {}
CSickOx::CSickOx(unsigned int id) : CRandomEvent(id) {}
CGraveSite::CGraveSite(unsigned int id) : CRandomEvent(id) {}
CThunderstorm::CThunderstorm(unsigned int id) : CRandomEvent(id) {}
CAbandonedWagon::CAbandonedWagon(unsigned int id) : CRandomEvent(id) {}
CBadWater::CBadWater(unsigned int id) : CRandomEvent(id) {}
CBrokenArm::CBrokenArm(unsigned int id) : CRandomEvent(id) {}
CBrokenLeg::CBrokenLeg(unsigned int id) : CRandomEvent(id) {}
CBrokenAxle::CBrokenAxle(unsigned int id) : CRandomEvent(id) {}
CBrokenTongue::CBrokenTongue(unsigned int id) : CRandomEvent(id) {}
CBrokenWheel::CBrokenWheel(unsigned int id) : CRandomEvent(id) {}
CHail::CHail(unsigned int id) : CRandomEvent(id) {}
CImpassableTrail::CImpassableTrail(unsigned int id) : CRandomEvent(id) {}
CIndianHelp::CIndianHelp(unsigned int id) : CRandomEvent(id) {}
CLostOx::CLostOx(unsigned int id) : CRandomEvent(id) {}
CLostPerson::CLostPerson(unsigned int id) : CRandomEvent(id) {}
CLostTrail::CLostTrail(unsigned int id) : CRandomEvent(id) {}
CNoGrass::CNoGrass(unsigned int id) : CRandomEvent(id) {}
CRoughTrail::CRoughTrail(unsigned int id) : CRandomEvent(id) {}
CSnakeBite::CSnakeBite(unsigned int id) : CRandomEvent(id) {}
CSnowBound::CSnowBound(unsigned int id) : CRandomEvent(id) {}
CSpoiledMeat::CSpoiledMeat(unsigned int id) : CRandomEvent(id) {}
CWrongTrail::CWrongTrail(unsigned int id) : CRandomEvent(id) {}
CSickPerson::CSickPerson(unsigned int id) : CRandomEvent(id) {}
CThief::CThief(unsigned int id) : CRandomEvent(id) {}
CWagonFire::CWagonFire(unsigned int id) : CRandomEvent(id) {}

short CUserGame::GetTemperature() { return Temperature; }

#pragma option -2
// RNDEVENT.CPP, lines 1383-1386. Probabilities are in thousandths.
int Trigger(short chance)
{
    return random(1000) < chance;
}

int CRandomEvent::GetPending() { return pending; }
int CRandomEvent::GetTime() { return eventtime; }
int CRandomEvent::IsTravelEvent() { return travelingevent; }
void CRandomEvent::SetPending(int state) { pending = state; }
