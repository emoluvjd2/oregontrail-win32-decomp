// Choose a trail event and apply its effects to the party.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"

// A day can leave several events pending. The travel window asks
// for the next one at each point in the journey. A handler updates
// the party before the window displays its message.

#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"

// These limits apply to the whole event table.
// Only RNDEVENT.CPP owns the event handlers. The user interface and the
// river model receive a CurrentEvent after a handler has made its changes.

const int scenesperevent = 8;
const int firstevent = 1;
const int lastevent = 34;

// Trigger tests each threshold against a roll from 0 through 999.
const int snakechance = 7;
const int indianchance = 50;
const int fruitchance = 40;
const int spoilchance = 100;
const int stormchance = 150;
const int fogchance = 60;
const int losttrailchance = 20;
const int roughtrailchance = 50;
const int prehallbrokenchance = 40;
const int posthallbrokenchance = 70;
const int lostchance = 10;
const int abandonedchance = 10;
const int badwaterchance = 500;
const int evenchance = 500;

// These are the endpoints of the extra breakage risk in pounds.
const int safeweight = 2750;
const int maxweight = 4330;

// Offsets into an event's eight illustration slots.
const int summerscene = 0;
const int winterscene = 1;
const int clouds = 2;

// Every resource of type 1000 describes one event. CopyDefaults
// prepares its message, illustration and sound for the travel window.
// The handlers below change the party before notifying the window.

// RNDEVENT.CPP. In the Win16 dispatch table SetPending precedes DoEvent.
class CRandomEvent {
protected:
    unsigned int eventID;
    int pending, eventtime;
    unsigned int title_id, base_id, bigbmp[scenesperevent], littlebmp;
    unsigned int soundeffect, midisound;
    int guidebookpage, travelingevent;

public:
    CRandomEvent();
    CRandomEvent(short eventid);
    virtual void SetPending(int state);
    int GetPending();
    int GetTime();
    // The CD records these resource getters as declarations only.
    inline unsigned int GetLittleBmp();
    inline unsigned int GetWav();
    inline unsigned int GetMidi();
    virtual void DoEvent();
    unsigned int GetBigBmp();
    void TellTheUser();
    void CopyDefaults();
    void DoDelay(short days);
    int IsTravelEvent();
};

// CRandomEvent occupies 38 bytes in the Win16 build.

// The game keeps the current stop loaded during travel. Use
// IsAtLandmark to tell whether the party has actually stopped.
// The next landmark alone cannot distinguish the two cases.

// An event may be restricted to travel between stops.
int IsAtLandmark();

// The event table has one unused slot before event 1.
CRandomEvent *events[eventtypes];
CurrentEvent currentevent;
static HWND mainwind;
signed char partname[30];

// Raft accidents happen while the player is steering. They bypass
// the daily event table and return a message directly to the caller.
//
// CSupplyList records what the party loses. It has one slot per
// kind of supply and one per traveler. TakeFromWagon applies the
// losses before the message is built.
//
// If there are losses, FillInSupplies formats the list and reports
// how many extra lines the dialog needs. A collision that costs
// nothing has its own message.
//
// The returned text lives in the shared message buffer, so deleting
// the temporary supply list leaves it available to the caller.

// A raft collision can cost both supplies and lives. A person lost
// here gets the same casualty label as in the river dialog.
char *raftaccident()
{
    short i;
    char drowned[12];
    CSupplyList *slist = new CSupplyList;

    // Each ox has a separate 40 percent chance of being lost.
    // Other goods lose a quantity from zero to the entire stock.
    for (i = 0; i < usergame->GetOxen(); ++i)
        if (random(100) < 40)
            ++slist->sl[ox];
    slist->sl[wheel] = random(usergame->GetWheels() + 1);
    slist->sl[food] = random(usergame->GetTotalFood() + 1);
    slist->sl[axle] = random(usergame->GetAxles() + 1);
    slist->sl[tongue] = random(usergame->GetTongues() + 1);
    slist->sl[bullet] = random(usergame->GetBullets() + 1);
    slist->sl[clothes] = random(usergame->GetClothing() + 1);

    if (usergame->PeopleCount() == 1) {
        if (random(100) < 40)
            slist->sl[people] = 1;
    } else {
        // With companions the leader is safe. Skip slot zero.
        for (i = 1; i < peoplemax; ++i) {
            if (random(100) < 40)
                slist->sl[people + i] = 1;
        }
    }

    // TakeFromWagon excludes travelers who have already died.
    slist->TakeFromWagon();

    // The original asks the support DLL for the drowning label.
    // That string actually belongs to the EXE.
    if (slist->SomethingThere()) {
        LoadString(Main::hSuppInst, 943, drowned, 11);
        currentevent.extralines = slist->FillInSupplies(drowned);
        usermessage.FillInMessage(940);
    } else {
        // The wagon survived without losing anything.
        usermessage.FillInMessage(941);
    }
    delete slist;
    return usermessage.GetFinishedMessage(secondperson);
}

// The event resources and the base class have the same layout.
// The record starts with a blank word where Borland stores the
// pointer to the class's virtual function table. Next come the
// event number, its pending flag and its time of day.
//
// The eight pictures are followed by the small illustration,
// sound IDs, guidebook page and travel restriction. A derived
// constructor replaces the blank pointer after the copy.
//
// The empty constructor leaves the event inactive. A handler
// with a resource ID instead takes its settings from the DLL.
// The event number also selects the handler in the daily table.

CRandomEvent::CRandomEvent()
{
    int i;
    for (i = 0; i < scenesperevent; ++i)
        bigbmp[i] = 0;
    eventID = pending = eventtime = littlebmp = soundeffect = midisound = 0;
}

// The resource constructor loads all 38 bytes, including the blank word.
CRandomEvent::CRandomEvent(short eventid)
{
    HGLOBAL hEvent;
    HRSRC evres;
    CRandomEvent *lpEvent;
    DWORD rsize;

    // The event ID selects the record in the resource DLL.
    // FindResource takes the ID before the type.
    evres = FindResource(Main::hSuppInst,
                         MAKEINTRESOURCE(eventid),
                         MAKEINTRESOURCE(1000));
    rsize = sizeof(CRandomEvent);

    hEvent = LoadResource(Main::hSuppInst, evres);
    lpEvent = (CRandomEvent *)LockResource(hEvent);

    memcpy(this, lpEvent, rsize);

    FreeResource(hEvent);
}

// Event defaults, individual handlers and the daily rolls.
void CRandomEvent::DoDelay(short days)
{
    if (usergame->GetRestingDays() < days)
        usergame->DowngradeWagonCondition(delayed, days);
    usermessage.SetDelay(days);
}

// Lines 215-236. Snow adds one to the scene index. Any non-clear sky adds two.
// BCC 5 doubles the index by addition where the original shifts.
void CRandomEvent::CopyDefaults()
{
    currentevent.answer = 0;
    currentevent.eventID = eventID;
    currentevent.smallbmp = littlebmp;
    currentevent.guidebookpage = guidebookpage;

    int scene;
    if (usergame->GetAccumsnow())
        scene = winterscene;
    else
        scene = summerscene;
    if (usergame->GetWeather())
        scene += clouds;
    currentevent.bigbmp = bigbmp[scene];

    currentevent.digiID = soundeffect;
    currentevent.midiID = midisound;
    currentevent.eventnamestring = eventID + 600;
    currentevent.summary = usermessage.GetFinishedMessage(secondperson);
    currentevent.logsummary = usermessage.GetFinishedMessage(firstperson);
}

// A pending event waits for its assigned time of day.
// The same flag also clears an event after it runs.
inline void CRandomEvent::SetPending(int state)
{
    pending = state;
}

// The travel window polls both values before dispatch.
inline int CRandomEvent::GetPending()
{
    return pending;
}

inline int CRandomEvent::GetTime()
{
    return eventtime;
}


// The event number also indexes the pending event flags.
// Names inferred from the class constructed for each resource ID.
enum TrailEventId {
    kPartyDeathEvent = 1, kOxDeathEvent = 2, kWellAgainEvent = 3,
    kEatAnOxEvent = 4, kBlizzardEvent = 5, kDustStormEvent = 6,
    kFogEvent = 7, kFoundFruitEvent = 8, kNoWaterEvent = 9,
    kSickOxEvent = 10, kThunderstormEvent = 11, kGraveSiteEvent = 12,
    kAbandonedWagonEvent = 13, kBadWaterEvent = 14, kBrokenArmEvent = 15,
    kBrokenLegEvent = 16, kBrokenAxleEvent = 17, kBrokenTongueEvent = 18,
    kBrokenWheelEvent = 19, kHailEvent = 20, kImpassableTrailEvent = 21,
    kIndianHelpEvent = 22, kLostOxEvent = 23, kLostPersonEvent = 24,
    kLostTrailEvent = 25, kNoGrassEvent = 26, kRoughTrailEvent = 27,
    kSnakeBiteEvent = 28, kSnowBoundEvent = 29, kSpoiledMeatEvent = 30,
    kWrongTrailEvent = 31, kWagonFireEvent = 32, kThiefEvent = 33,
    kSickPersonEvent = 34
};


inline void CRandomEvent::TellTheUser()
{
    // The final death notice is still shown when the entire party dies.
    // SendMessage returns only after the player answers.
    if (usergame->PeopleCount() > 0 || eventID == kPartyDeathEvent)
        SendMessage(mainwind, 0x477, eventID, (long)&currentevent);
}

// Only a derived handler can supply a real message.
void CRandomEvent::DoEvent()
{
    currentevent.summary = (signed char *)OT_TEXT_EVENT_MISSING;
}

// Travel events need a moving wagon between landmarks.
inline int CRandomEvent::IsTravelEvent()
{
    return travelingevent;
}

// Each event subclass passes its resource ID to the same base constructor.
// The specific handler decides when the event can occur and what it costs.
#define EVENT_CONSTRUCTOR(name) name(unsigned int id) : CRandomEvent(id) {}

// A blizzard changes the sky after selecting its illustration.

class CBlizzard : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBlizzard)
    virtual void DoEvent();
};

// The morning dispatch skips this storm if the wagon is stopped.
void CBlizzard::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    usermessage.FillInMessage(720);
    usergame->SetWeather(blizzard);
    usergame->SetAccumsnow(usergame->GetAccumsnow() + 800);
    TellTheUser();
}

// Death of an ox
//
// The game keeps one sickness flag for the entire team. Losing an
// ox clears it. With no ox left to pull the wagon, the party must
// acquire another one before continuing.

class CDeadOx : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CDeadOx)
    virtual void DoEvent();
};

// The sickness flag must be cleared before reporting the loss.
void CDeadOx::DoEvent()
{
    CopyDefaults();
    usermessage.FillInMessage(741);
    usergame->SetSickOx(0);
    usergame->SetOxen(usergame->GetOxen() - 1);
    if (!usergame->GetOxen())
        usergame->DowngradeWagonCondition(needox, 0);
    TellTheUser();
}

// All travelers who recover on the same day share one pending
// event. Each party slot has its own flag.
class CWellAgain : public CRandomEvent {
    friend void pascal SetWellEvent(short v);
    int people[peoplemax];
public:
    CWellAgain(unsigned int id) : CRandomEvent(id) {
        memset(people, 0, sizeof people);
    }
    virtual void SetPending(int state);
    virtual void DoEvent();
};

// Clearing the event also clears every recovery flag.
void CWellAgain::SetPending(int state)
{
    pending = state;
    if (!state)
        memset(people, 0, sizeof people);
}

// Announce each recovery separately. A single event can show
// more than one message. Clear the flag before sending each
// notification to the travel window.
void CWellAgain::DoEvent() {
    int i;
    CopyDefaults();
    for (i = 0; i < peoplemax; ++i) {
        if (people[i] == 1) {
            usermessage.SetEntity((signed char *)usergame->GetName(i));
            usermessage.FillInMessage(712);
            people[i] = 0;
            TellTheUser();
        }
    }
}

// When the party cannot hunt, it can butcher an ox for food.
// The player receives the offer through the ordinary event dialog.
//
// Declining the offer sets a latch. Another death lets the
// party reconsider. CDeath therefore needs access to oktoask.

class CEatAnOx : public CRandomEvent {
    friend class CDeath;
    int oktoask;
public:
    CEatAnOx(unsigned int id) : CRandomEvent(id) { oktoask = 1; }
    virtual void DoEvent();
};

void CEatAnOx::DoEvent()
{
    signed char temp[30];
    int yield;
    CopyDefaults();

    // If ammunition remains, the party can still hunt.
    if (!oktoask || usergame->GetBullets())
        return;
    LoadString(Main::hInstance, 900 + (usergame->GetOxen() > 1), temp, 29);
    wsprintf(partname, "%d %s", usergame->GetOxen(), temp);
    usermessage.SetSupply(partname);

    usermessage.FillInMessage(716);
    currentevent.answer = -1;
    TellTheUser();

    if (currentevent.answer == 6 || currentevent.answer == 1) {
        DoDelay(1);
        yield = 175 + random(100);
        usergame->SetPerishableFood(yield);
        usergame->SetSickOx(0);
        usergame->SetOxen(usergame->GetOxen() - 1);
        if (!usergame->GetOxen())
            usergame->DowngradeWagonCondition(needox, 0);
        wsprintf(partname, "%d", yield);
        usermessage.FillInMessage(717);
        TellTheUser();
    } else
        oktoask = 0;
}

// River crossings can mark several travelers for a single notice.
// The person indices remain valid while the event is pending.
class CDeath : public CRandomEvent {
    friend void pascal SetDrowningEvent(short v);
public:
    CDeath(unsigned int id) : CRandomEvent(id) { memset(drownedfolk, 0, sizeof drownedfolk); }
    virtual void SetPending(int state);
    virtual void DoEvent();
private:
    int drownedfolk[peoplemax];
};

void CDeath::SetPending(int state)
{
    pending = state;
    if (!state)
        memset(drownedfolk, 0, sizeof drownedfolk);
}

// Gather the names in reverse party order. The number of casualties
// determines the punctuation and the verb in the message.
void CDeath::DoEvent()
{
    int drownedcount = 0;
    signed char msg[120];
    signed char *drownednames[peoplemax];
    int i;

    for (i = peoplemax - 1; i >= 0; --i) {
        if (drownedfolk[i]) {
            drownednames[drownedcount] = usergame->GetName(i);
            ++drownedcount;
        }
    }
    if (drownedcount) {
        switch (drownedcount) {
        case 1:
            wsprintf(msg, OT_TEXT_DROWN_ONE, drownednames[0]);
            break;
        case 2:
            wsprintf(msg, OT_TEXT_DROWN_TWO, drownednames[0], drownednames[1]);
            break;
        case 3:
            wsprintf(msg, OT_TEXT_DROWN_THREE,
                     drownednames[0], drownednames[1], drownednames[2]);
            break;
        case 4:
            wsprintf(msg, OT_TEXT_DROWN_FOUR,
                     drownednames[0], drownednames[1], drownednames[2], drownednames[3]);
            break;
        case 5:
            wsprintf(msg, OT_TEXT_DROWN_FIVE,
                     drownednames[0], drownednames[1], drownednames[2], drownednames[3], drownednames[4]);
            break;
        }
        strcpy(usermessage.GetFinishedMessage(secondperson), msg);
        strcpy(usermessage.GetFinishedMessage(firstperson), "");
        memset(drownedfolk, 0, sizeof drownedfolk);
    }
    CopyDefaults();
    DoDelay(1);
    TellTheUser();
    ((CEatAnOx *)events[kEatAnOxEvent])->oktoask = 1;
}

// Weather and trail conditions
//
// Storms affect travel time and the sky independently. Dust and
// fog cost a day without changing the rain total. Hail and thunder
// also add water. If the new delay exceeds the remaining wait,
// DoDelay adds the full delay to the countdown.

class CDustStorm : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CDustStorm)
    virtual void DoEvent();
};

// The dust storm replaces the current sky.
void CDustStorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    usergame->SetWeather(duststorm);
    usermessage.FillInMessage(724);
    TellTheUser();
}

// Fog is scheduled separately from the three storm events.
// Once a storm is pending the daily roll skips the fog test.
//
// The next day can bring a different sky. The delay survives
// that change in weather.

class CFog : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CFog)
    virtual void DoEvent();
};

void CFog::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    usergame->SetWeather(fog);
    usermessage.FillInMessage(728);
    TellTheUser();
}

// Wild fruit goes into the perishable reserve. Its weight counts
// toward the same food limit as the ordinary supplies.
//
// The party can take up to twenty pounds. The message also runs
// when the wagon already contains all the food it can carry.

class CFoundFruit : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CFoundFruit)
    virtual void DoEvent();
};

// Count both kinds of food when checking the remaining space.
void CFoundFruit::DoEvent()
{
    int newfood = 20;
    int totalfood = usergame->GetFood() + usergame->GetPerishableFood();

    CopyDefaults();
    if (totalfood + newfood > foodmax)
        newfood = foodmax - totalfood;
    usergame->SetPerishableFood(usergame->GetPerishableFood() + newfood);
    usermessage.FillInMessage(732);
    TellTheUser();
}

// A dry stop raises the health risk. The bad water event
// uses twice the penalty.
class CNoWater : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CNoWater)
    virtual void DoEvent();
};

void CNoWater::DoEvent()
{
    CopyDefaults();
    usergame->SetHealthRisk(10);
    usermessage.FillInMessage(736);
    TellTheUser();
}

// A farmer can avert this event. A second illness in an
// already sick team costs one ox.
class CSickOx : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CSickOx)
    virtual void DoEvent();
};
// A farmer's roll can prevent even the loss of an already sick ox.
void CSickOx::DoEvent()
{
    int healed = 0;

    if (!usergame->GetOxen())
        return;

    if (usergame->GetOccupation() == farmer) {
        healed = random(2);
        if (healed)
            return;
    }

    if (usergame->GetSickOx()) {
        events[kOxDeathEvent]->DoEvent();
        return;
    }

    usergame->SetSickOx(1);
    CopyDefaults();
    usermessage.FillInMessage(740);
    TellTheUser();
    if (usergame->GetOxen() == 1) {
        usergame->DowngradeWagonCondition(needox, 0);
    }
}

// The rain counter uses a hundred units for this storm and
// fifty for hail.
class CThunderstorm : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CThunderstorm)
    virtual void DoEvent();
};

void CThunderstorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    usergame->SetWeather(thunderstorm);
    usergame->SetAccumrain(usergame->GetAccumrain() + 100);
    usermessage.FillInMessage(746);
    TellTheUser();
}

// Mark the grave seen after the dialog returns.
class CGraveSite : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CGraveSite)
    virtual void DoEvent();
};

void CGraveSite::DoEvent()
{
    CopyDefaults();
    usermessage.FillInMessage(750);
    TellTheUser();
    grave->seen = 1;
}

// The party may salvage wagon parts, ammunition or clothes.
// Roll separately for each item.
class CAbandonedWagon : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CAbandonedWagon)
    virtual void DoEvent();
};

void CAbandonedWagon::DoEvent()
{
    // A successful roll offers one to three parts or sets of
    // clothes, or twenty to forty rounds of ammunition.
    // AddToWagon reduces the offer to the space available.
    CSupplyList *slist = new CSupplyList;

    if (random(2))
        slist->sl[wheel] = random(3) + 1;
    if (random(2))
        slist->sl[axle] = random(3) + 1;
    if (random(2))
        slist->sl[tongue] = random(3) + 1;
    if (random(2))
        slist->sl[bullet] = random(21) + 20;
    if (random(2))
        slist->sl[clothes] = random(3) + 1;

    CopyDefaults();
    // The message lists just the goods actually taken.
    slist->AddToWagon();
    if (slist->SomethingThere()) {
        currentevent.extralines = slist->FillInSupplies((signed char *)"");
        usermessage.FillInMessage(754);
    } else
        usermessage.FillInMessage(755);

    TellTheUser();
    delete slist;
}

// Set the health risk before the dialog so the next health
// update includes the penalty.
class CBadWater : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBadWater)
    virtual void DoEvent();
};

void CBadWater::DoEvent()
{
    CopyDefaults();
    usergame->SetHealthRisk(20);
    usermessage.FillInMessage(758);
    TellTheUser();
}

// An injury can prolong recovery. Keep the old counter if
// it already runs longer.
class CBrokenArm : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBrokenArm)
    virtual void DoEvent();
};
// Roll 28 to 33 days for the fracture and keep the longer recovery.
void CBrokenArm::DoEvent()
{
    int vic = usergame->GetVictim();
    usergame->SetHealthCondition(vic, broken_arm);
    int downtime = random(6) + 28;
    if (usergame->GetHealthCounter(vic) < downtime)
        usergame->SetHealthCounter(vic, downtime);

    CopyDefaults();
    usermessage.SetEntity((signed char *)usergame->GetName(vic));
    usermessage.FillInMessage(762);
    TellTheUser();
}

// Use the same recovery range as a broken arm, but a
// different condition and message.
class CBrokenLeg : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBrokenLeg)
    virtual void DoEvent();
};
// Replace the diagnosis with a broken leg even if the old timer is longer.
void CBrokenLeg::DoEvent()
{
    int vic = usergame->GetVictim();
    usergame->SetHealthCondition(vic, broken_leg);
    int downtime = random(6) + 28;
    if (usergame->GetHealthCounter(vic) < downtime)
        usergame->SetHealthCounter(vic, downtime);

    CopyDefaults();
    usermessage.SetEntity((signed char *)usergame->GetName(vic));
    usermessage.FillInMessage(766);
    TellTheUser();
}

// Lines 758-802. Declining a repair shifts both failure messages to
// a second group of string resources.
short FixWagonPart(CRandomEvent *e, short spares, short brokepart)
{
    // A repair attempt costs one day. A blacksmith or carpenter
    // has a three in four chance of success. Everyone else has
    // an even chance. Declining leaves the chance at zero.
    //
    // The caller stores the returned number of spares and the
    // wagon retains any condition set by the failed repair.
    int chanceoffixing;
    unsigned int str;
    unsigned int tryfactor = 3;

    e->CopyDefaults();
    usermessage.FillInMessage(774);
    currentevent.answer = -1;
    e->TellTheUser();

    // Both Yes and OK accept the repair.
    chanceoffixing = 0;
    if (currentevent.answer == 6 || currentevent.answer == 1) {
        e->DoDelay(1);
        tryfactor = 0;
        if (usergame->GetOccupation() == blacksmith || usergame->GetOccupation() == carpenter)
            chanceoffixing = 75;
        else
            chanceoffixing = 50;
    }
    if (random(100) < chanceoffixing)
        str = 771;
    else {
        // A spare can get the wagon moving immediately.
        if (spares) {
            str = 772 + tryfactor;
            --spares;
        } else {
            // The party must find a replacement part.
            str = 773 + tryfactor;
            usergame->DowngradeWagonCondition(brokepart, 0);
        }
    }
    usermessage.FillInMessage(str);
    e->TellTheUser();
    return spares;

}

// The supply string names the broken part. The repair
// message refers to it by name.
class CBrokenAxle : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBrokenAxle)
    virtual void DoEvent();
};

void CBrokenAxle::DoEvent()
{
    LoadString(Main::hInstance, 908, partname, sizeof partname - 1);
    usermessage.SetSupply(partname);

    // FixWagonPart returns the number of spares left after the attempt.
    usergame->SetAxles(FixWagonPart(this, usergame->GetAxles(), needaxle));
}

// A failed repair leaves the wagon without a tongue unless
// the party carries a spare.
class CBrokenTongue : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBrokenTongue)
    virtual void DoEvent();
};

void CBrokenTongue::DoEvent()
{
    LoadString(Main::hInstance, 910, partname, sizeof partname - 1);
    usermessage.SetSupply(partname);

    // FixWagonPart returns the number of spares left after the attempt.
    usergame->SetTongues(FixWagonPart(this, usergame->GetTongues(), needtongue));
}

// Count spare wheels only. The wheel on the wagon is
// already part of the equipment.
class CBrokenWheel : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CBrokenWheel)
    virtual void DoEvent();
};

void CBrokenWheel::DoEvent()
{
    LoadString(Main::hInstance, 906, partname, sizeof partname - 1);
    usermessage.SetSupply(partname);

    // FixWagonPart returns the number of spares left after the attempt.
    usergame->SetWheels(FixWagonPart(this, usergame->GetWheels(), needwheel));
}

// Hail adds half as much rain as a thunderstorm and costs
// the same day of travel.
class CHail : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CHail)
    virtual void DoEvent();
};

void CHail::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    usergame->SetWeather(hail);
    usergame->SetAccumrain(usergame->GetAccumrain() + 50);
    usermessage.FillInMessage(778);
    TellTheUser();
}

// The trail stays blocked for one to ten days. A longer
// existing delay takes precedence.
class CImpassableTrail : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CImpassableTrail)
    virtual void DoEvent();
};

void CImpassableTrail::DoEvent()
{
    CopyDefaults();
    DoDelay(random(10) + 1);
    usermessage.FillInMessage(780);
    TellTheUser();
}

// Snow depth and the next landmark select the illustration.

class CIndianHelp : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CIndianHelp)
    virtual void DoEvent();
};

void CIndianHelp::DoEvent()
{
    int scene = 0;
    int lm = usergame->GetNextLandmark();

    CopyDefaults();

    if (usergame->GetAccumsnow() > 10) {
        if (usergame->GetNextLandmark() <= soda_springs)
            scene = 0;
        else
            scene = 1;
    } else {
        // The other six scenes follow the route from east to west.
        switch (lm) {
        case independence:
        case kansas_river:
        case big_blue_river:
        case fort_kearney:
            scene = 2;
            break;

        case chimney_rock:
        case fort_laramie:
            scene = 3;
            break;

        case independence_rock:
        case south_pass:
            scene = 4;
            break;

        case fort_bridger:
        case green_river:
        case soda_springs:
            scene = 5;
            break;

        case fort_hall:
        case snake_river:
        case fort_boise:
            scene = 6;
            break;

        default:
            scene = 7;
            break;
        }
    }

    currentevent.bigbmp = bigbmp[scene];

    // The gift goes directly into the perishable food reserve.
    // This handler adds the full amount without a capacity test.
    usergame->SetPerishableFood(usergame->GetPerishableFood() + 30);
    usermessage.FillInMessage(784);
    TellTheUser();
}

// Looking for a missing ox costs time. The search leaves
// the size of the team unchanged.
class CLostOx : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CLostOx)
    virtual void DoEvent();
};

void CLostOx::DoEvent()
{
    CopyDefaults();
    DoDelay(random(3) + 1);
    usermessage.FillInMessage(788);
    TellTheUser();
}

// Only a companion can wander off. Slot zero belongs to the
// leader and ends this event.
class CLostPerson : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CLostPerson)
    virtual void DoEvent();
};
// Searching for the missing companion can delay travel by one to five days.
void CLostPerson::DoEvent()
{
    CopyDefaults();
    int vic = usergame->GetVictim();
    if (vic) {
        usermessage.SetEntity((signed char *)usergame->GetName(vic));
        DoDelay(random(5) + 1);
        usermessage.FillInMessage(792 + random(3));
        TellTheUser();
    }
}

// Losing the trail delays the journey. The wagon stays on
// its current route segment.
class CLostTrail : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CLostTrail)
    virtual void DoEvent();
};

void CLostTrail::DoEvent()
{
    CopyDefaults();
    DoDelay(random(5) + 1);
    usermessage.FillInMessage(796);
    TellTheUser();
}

// A team needs grazing. Choose the singular or plural name
// according to the number of oxen.
class CNoGrass : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CNoGrass)
    virtual void DoEvent();
};
// Skip the grazing warning if the wagon has no oxen.
void CNoGrass::DoEvent()
{
    signed char oxstr[10];
    if (usergame->GetOxen()) {
        CopyDefaults();
        LoadString(Main::hInstance, 900 + (usergame->GetOxen() > 1), oxstr, 9);
        usermessage.SetSupply(oxstr);
        usermessage.FillInMessage(800);
        TellTheUser();
    }
}

// Rough ground sets the health penalty for the next day.
// DaysEvents rolls separately for broken wagon parts.
class CRoughTrail : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CRoughTrail)
    virtual void DoEvent();
};

void CRoughTrail::DoEvent()
{
    CopyDefaults();
    usergame->SetHealthRisk(10);
    usermessage.FillInMessage(804);
    TellTheUser();
}

// The bite takes nine to twelve days to heal. Keep any
// longer recovery already under way.
class CSnakeBite : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CSnakeBite)
    virtual void DoEvent();
};
// A lone leader can suffer a bite when no companions remain.
void CSnakeBite::DoEvent()
{
    CopyDefaults();
    int vic = usergame->GetVictim();
    int downtime = random(4) + 9;
    usergame->SetHealthCondition(vic, snake_bite);
    if (usergame->GetHealthCounter(vic) < downtime)
        usergame->SetHealthCounter(vic, downtime);
    usermessage.SetEntity((signed char *)usergame->GetName(vic));
    usermessage.FillInMessage(808);
    TellTheUser();
}

// A snowbound wagon must wait one to ten days before the
// party can travel again.
class CSnowBound : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CSnowBound)
    virtual void DoEvent();
};

void CSnowBound::DoEvent()
{
    CopyDefaults();
    DoDelay(random(10) + 1);
    usermessage.FillInMessage(812);
    TellTheUser();
}

// Spoilage affects perishable food only. Round the loss
// down to a whole number of pounds.
class CSpoiledMeat : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CSpoiledMeat)
    virtual void DoEvent();
};
// Below ten pounds of perishable food, the loss rounds down to zero.
void CSpoiledMeat::DoEvent()
{
    signed char temp[40];
    signed char foodstr[40];
    int spoils = usergame->GetPerishableFood() * 10 / 100;
    if (spoils) {
        usergame->SetPerishableFood(usergame->GetPerishableFood() - spoils);
        CopyDefaults();
        LoadString(Main::hInstance, 912 + (spoils > 1), temp, 39);
        wsprintf(foodstr, "%d %s", spoils, temp);
        usermessage.SetSupply(foodstr);
        usermessage.FillInMessage(816);
        TellTheUser();
    }
}

// The detour costs up to five days. It leaves the
// destination and remaining miles intact.
class CWrongTrail : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CWrongTrail)
    virtual void DoEvent();
};

void CWrongTrail::DoEvent()
{
    CopyDefaults();
    DoDelay(random(5) + 1);
    usermessage.FillInMessage(820);
    TellTheUser();
}

// A new illness can be fatal to an already sick or injured traveler.

class CSickPerson : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CSickPerson)
    virtual void DoEvent();
};

void CSickPerson::DoEvent()
{
    const short deathoffset = 6;
    short vic;
    short health;
    short chanceofsaving = 0;
    short disease;
    short PTO; // Days remaining on the current health counter.
    int death = 0;
    unsigned int strid;

    CopyDefaults();

    vic = usergame->GetVictim();
    disease = random(6) + 1;
    strid = 699 + disease;
    usermessage.SetEntity((signed char *)usergame->GetName(vic));
    health = usergame->GetHealthCondition(vic);
    if (health != healthy) {
        death = 1;
        int AtFort = !usergame->MilesToNextLandmark() && landmark->GetLandmarkType() == fort;
        // Only a companion can be saved here.
        if (vic && (AtFort || usergame->GetOccupation() == doctor)) {
            if (health == broken_leg || health == broken_arm) {
                chanceofsaving = 50;
            } else chanceofsaving = 30;
            if (random(100) < chanceofsaving) {
                death = 0;
                usermessage.FillInMessage(713);
                TellTheUser();
                PTO = usergame->GetHealthCounter(vic);
                if (PTO < 3)
                    usergame->SetHealthCounter(vic, PTO + random(3));
                return;
            }
        }
    } else {
        // The first illness starts a nine to eleven day recovery.
        usergame->SetHealthCondition(vic, disease);
        usergame->SetHealthCounter(vic, random(3) + 9);
    }
    if (death) {
        usergame->SetHealthCondition(vic, dead);
        strid += deathoffset;
        if (usergame->GetGroupHealth() > 105)
            usergame->SetGroupHealth(105);
        if (!vic) {
            usermessage.EndOfJournal = 1;
            usergame->LogTime = usergame->SimTime;
            usergame->LogTime.NextDay();
        }
    }

    // The death event delivers its own notification.
    usermessage.FillInMessage(strid);
    if (death)
        events[kPartyDeathEvent]->SetPending(1);
    else
        TellTheUser();
}

// If no goods can be taken, the thief tries to steal cash.

class CThief : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CThief)
    virtual void DoEvent();
};
// Oxen and clothes use the wagon count. Food and bullets use a limit of 100.
void CThief::DoEvent()
{
    signed char itemname[40];
    signed char ItemAndQty[40];
    int item;
    // If the theft leaves less than a dollar, give one dollar back.
    BOOL thwarted = FALSE;
    CSupplyList *slist = new CSupplyList;
    int stolengood = random(4);
    switch (stolengood) {
    case 0:
        slist->sl[ox] = random(usergame->GetOxen()) + 1;
        item = ox;
        if (!random(4))
            usergame->SetSickOx(0);
        if (usergame->GetOxen() == slist->sl[ox]) {
            usergame->SetSickOx(0);
            usergame->DowngradeWagonCondition(needox, 0);
        }
        break;
    case 1:
        slist->sl[clothes] = random(usergame->GetClothing()) + 1;
        item = clothes;
        break;
    case 2:
        slist->sl[bullet] = random(100) + 1;
        item = bullet;
        break;
    case 3:
        slist->sl[food] = random(100) + 1;
        item = food;
        break;
    }
    slist->TakeFromWagon();
    if (!slist->SomethingThere()) {
        item = dollar;
        slist->sl[dollar] = random(100) + 1;
        slist->TakeFromWagon();
        if (usergame->GetMoney() < 100) {
            --slist->sl[dollar];
            usergame->SetMoney(usergame->GetMoney() + 100);
            if (slist->sl[dollar] < 1)
                thwarted = TRUE;
        }
    }
    if (!thwarted) {
        CopyDefaults();
        LoadString(Main::hInstance, 900 + item * 2 + (slist->sl[item] > 1), itemname, sizeof itemname - 1);
        wsprintf(ItemAndQty, "%d %s", slist->sl[item], itemname);
        usermessage.SetSupply(ItemAndQty);
        usermessage.FillInMessage(824);
        TellTheUser();
    }
    delete slist;
}

// Fire can destroy several types of supplies. No oxen or
// party members enter the draw.
class CWagonFire : public CRandomEvent
{
public:
    EVENT_CONSTRUCTOR(CWagonFire)
    virtual void DoEvent();
};

void CWagonFire::DoEvent()
{
    // A selected item can lose any quantity up to the entire stock.
    CSupplyList *slist = new CSupplyList;

    if (random(2))
        slist->sl[wheel] = random(usergame->GetWheels() + 1);
    if (random(2))
        slist->sl[food] = random(usergame->GetTotalFood() + 1);
    if (random(2))
        slist->sl[axle] = random(usergame->GetAxles() + 1);
    if (random(2))
        slist->sl[tongue] = random(usergame->GetTongues() + 1);
    if (random(2))
        slist->sl[bullet] = random(usergame->GetBullets() + 1);
    if (random(2))
        slist->sl[clothes] = random(usergame->GetClothing() + 1);

    CopyDefaults();
    // Report the actual losses after adjusting the inventory.
    slist->TakeFromWagon();
    if (slist->SomethingThere()) {
        currentevent.extralines = slist->FillInSupplies((signed char *)"");
        usermessage.FillInMessage(828);
        TellTheUser();
    }
    delete slist;
}

#undef EVENT_CONSTRUCTOR

// An event ID serves two purposes. It indexes the handler array and
// selects the 38-byte record loaded by the base constructor. Keep the
// array index and constructor argument in step when reading this list.
//
// IDs run from 1 through 34. Leave slot zero unused. The grave handler
// is created before the thunderstorm handler. The last three handlers
// are created in reverse order.
//
// Borland emits the inline constructors in order of first use.
// Changing the allocation order would also change their addresses.
// GenerateRandomEvents always scans by ID, regardless of the order
// in which these objects were created.
void initevents()
{
    events[1] = new CDeath(1);
    events[2] = new CDeadOx(2);
    events[3] = new CWellAgain(3);
    events[4] = new CEatAnOx(4);
    events[5] = new CBlizzard(5);
    events[6] = new CDustStorm(6);
    events[7] = new CFog(7);
    events[8] = new CFoundFruit(8);
    events[9] = new CNoWater(9);
    events[10] = new CSickOx(10);
    events[12] = new CGraveSite(12);
    events[11] = new CThunderstorm(11);
    events[13] = new CAbandonedWagon(13);
    events[14] = new CBadWater(14);
    events[15] = new CBrokenArm(15);
    events[16] = new CBrokenLeg(16);
    events[17] = new CBrokenAxle(17);
    events[18] = new CBrokenTongue(18);
    events[19] = new CBrokenWheel(19);
    events[20] = new CHail(20);
    events[21] = new CImpassableTrail(21);
    events[22] = new CIndianHelp(22);
    events[23] = new CLostOx(23);
    events[24] = new CLostPerson(24);
    events[25] = new CLostTrail(25);
    events[26] = new CNoGrass(26);
    events[27] = new CRoughTrail(27);
    events[28] = new CSnakeBite(28);
    events[29] = new CSnowBound(29);
    events[30] = new CSpoiledMeat(30);
    events[31] = new CWrongTrail(31);
    events[34] = new CSickPerson(34);
    events[33] = new CThief(33);
    events[32] = new CWagonFire(32);
}

// Event lifetime
//
// Pending flags survive from one time of day to the next. Resetting
// a game clears those flags, but reuses the same event objects.
//
// The party's save record does not own these pointers. The application
// calls cleanupevents when it releases the journey data. Each handler
// was allocated with new, including handlers that have never run.
//
// Destruction follows event number order. It deliberately skips slot
// zero, which the constructor list leaves empty.
//
// The caller must finish dispatch before freeing the objects.
void cleanupevents()
{
    int i;

    for (i = firstevent; i <= lastevent; ++i)
        delete events[i];
}

// The thresholds at the start of the module are in thousandths.
inline int Trigger(short chance)
{
    return random(1000) < chance;
}

void SetEvent(int e)
{
    events[e]->SetPending(1);
}

void ClearEvent(int e)
{
    events[e]->SetPending(0);
}

void pascal SetWellEvent(short v)
{
    events[kWellAgainEvent]->SetPending(1);
    ((CWellAgain *)events[kWellAgainEvent])->people[v] = 1;
}

void pascal SetDrowningEvent(short v)
{
    events[kPartyDeathEvent]->SetPending(1);
    ((CDeath *)events[kPartyDeathEvent])->drownedfolk[v] = 1;
}

// Pick a part now. The repair dialog later determines whether the
// party needs a spare, loses a day or has to wait for supplies.
void BreakAPart()
{
    int k = random(3);
    switch (k) {
    case 0:
        SetEvent(kBrokenAxleEvent);
        break;
    case 1:
        SetEvent(kBrokenTongueEvent);
        break;
    case 2:
        SetEvent(kBrokenWheelEvent);
        break;
    }
}

// Daily event selection
//
// These tests queue handlers. GenerateRandomEvents will decide which
// ones can run at the next time of day. Selecting an event twice
// still sets just one pending flag.
//
// The tests consume draws in order. A failed prerequisite can skip
// a draw, so checking the wagon or the weather first can affect the
// rest of the day even when the final probability looks the same.
//
// The early tests cover snow, temperature, food and foraging.
// The later tests cover the route and the condition of the party.

void DaysEvents()
{
    int i, j;
    long chanceofbreak;
    int AfterFortHall;
    int BrokenPart = 0;
    int StormPending;
    int WagonStopped;

    // Fort Hall itself is still on the first part of the trail.
    if (usergame->GetNextLandmark() > fort_hall)
        AfterFortHall = 1;
    else
        AfterFortHall = 0;

    // Deep snow can stop the wagon even on a day with no new snow.
    if (usergame->GetAccumsnow() > 3000)
        SetEvent(kSnowBoundEvent);

    // Bites and spoiled meat each get their own roll.
    if (usergame->GetTemperature() >= warm) {
        if (Trigger(snakechance))
            SetEvent(kSnakeBiteEvent);
        if (Trigger(spoilchance))
            SetEvent(kSpoiledMeatEvent);
    }

    // Only a party that has run out of food rolls for help.
    if (!usergame->GetTotalFood())
        if (Trigger(indianchance))
            SetEvent(kIndianHelpEvent);

    // Forage between landmarks or at stops other than forts.
    if (usergame->MilesToNextLandmark() > 0 || landmark->GetLandmarkType() != fort) {
        i = usergame->SimTime.GetMonth();
        if (i >= may && i <= september)
            if (Trigger(fruitchance))
                SetEvent(kFoundFruitEvent);
    }

    WagonStopped = usergame->GetRestingDays() > 0 || usergame->GetWagonCondition();

    // Sky and temperature together determine the possible storms.
    i = usergame->GetWeather();
    j = usergame->GetTemperature();
    if (i == veryrainy || i == snowy || i == verysnowy ||
        i == thunderstorm || i == blizzard || i == hail || j == cold || j == verycold) {
        if (Trigger(stormchance) && !WagonStopped) {
            if (usergame->GetAccumrain() < 5 && !usergame->GetAccumsnow() &&
                usergame->GetNextLandmark() > fort_kearney &&
                usergame->GetNextLandmark() <= snake_river)
                SetEvent(kDustStormEvent);
            else {
                if (j == verycold || j == cold)
                    SetEvent(kBlizzardEvent);
                if (j == veryhot || j == hot)
                    SetEvent(kThunderstormEvent);
            }
        }
    }
    StormPending = events[kDustStormEvent]->GetPending() || events[kBlizzardEvent]->GetPending() || events[kThunderstormEvent]->GetPending();

    // The same roll selects fog in the east and hail in the west.
    if (!StormPending && !WagonStopped) {
        if (Trigger(fogchance)) {
            if (j < veryhot && !AfterFortHall)
                SetEvent(kFogEvent);
            if (j == veryhot && AfterFortHall)
                SetEvent(kHailEvent);
        }
    }

    // Losing the trail and taking a wrong turn have equal odds.
    if (Trigger(losttrailchance)) {
        if (Trigger(evenchance))
            SetEvent(kLostTrailEvent);
        else
            SetEvent(kWrongTrailEvent);
    }

    // Rough and impassable trails only occur beyond Fort Hall.
    if (AfterFortHall) {
        if (Trigger(roughtrailchance)) {
            if (Trigger(evenchance))
                SetEvent(kRoughTrailEvent);
            else
                SetEvent(kImpassableTrailEvent);
        }
    }

    // The chance of injury or equipment failure rises after Fort Hall.
    if (AfterFortHall)
        i = posthallbrokenchance;
    else
        i = prehallbrokenchance;
    if (Trigger(i)) {
        j = random(3);
        switch (j) {
        case 0:
            if (Trigger(evenchance))
                SetEvent(kBrokenArmEvent);
            else
                SetEvent(kBrokenLegEvent);
            break;

        case 1:
            SetEvent(kSickOxEvent);
            break;

        case 2:
            BreakAPart();
            BrokenPart = 1;
            break;
        }
    }

    // Excess weight increases the risk, up to a fifty percent chance.
    if ((i = usergame->GetWagonWeight()) > safeweight) {
        chanceofbreak = (i - safeweight) * long(evenchance) / (maxweight - safeweight);
        if (chanceofbreak > evenchance)
            chanceofbreak = evenchance;
        if (!BrokenPart && Trigger(chanceofbreak))
            BreakAPart();
        if (!events[kSickOxEvent]->GetPending() &&
            Trigger(chanceofbreak))
            SetEvent(kSickOxEvent);
    }

    // A separate roll selects a missing traveler, lost ox or wagon fire.
    if (Trigger(lostchance)) {
        i = random(3);
        switch (i) {
        case 0:
            SetEvent(kLostPersonEvent);
            break;
        case 1:
            SetEvent(kLostOxEvent);
            break;
        case 2:
            SetEvent(kWagonFireEvent);
            break;
        }
    }

    // Split a successful roll evenly between the wagon and the thief.
    if (Trigger(abandonedchance)) {
        if (Trigger(evenchance))
            SetEvent(kAbandonedWagonEvent);
        else
            SetEvent(kThiefEvent);
    }

    // Dry ground can leave the animals without grass or water.
    if (usergame->GetAccumrain() <= 10 && Trigger(badwaterchance)) {
        if (Trigger(400))
            SetEvent(kNoGrassEvent);
        // Only a failed grass roll reaches the second water test.
        else if (Trigger(400))
            SetEvent(kNoWaterEvent);
        else
            SetEvent(kBadWaterEvent);
    }

    // The daily illness roll is skipped at a fort. Its threshold
    // uses group health, while the handler tests the chosen person.
    if (usergame->MilesToNextLandmark() > 0 || landmark->GetLandmarkType() != fort) {
        if (random(60) < usergame->GetGroupHealth() / 15 + 1)
            SetEvent(kSickPersonEvent);
    }

}

// Dispatch pending events
//
// The CD schedules events 1-12 in the morning, 13-31 at midday and
// 32-34 at night. Each time comes from a type 1000 record in the DLL.
//
// Ten events can run while the wagon is at a landmark or waiting for
// repairs. The other 24 require a usable wagon and a position
// between landmarks. When the scheduled time arrives the flag clears
// even if the travel test prevents the handler from running.
//
// A handler can schedule another event. A higher ID can still run in
// this pass. A lower ID has already had its turn.
//
// Return whether any handler ran, even if it showed no dialog.

int GenerateRandomEvents(HWND hwnd, unsigned int time)
{
    int i;
    int didevent = 0;

    mainwind = hwnd;
    for (i = firstevent; i <= lastevent; ++i) {
        // A pending event with a different time stays in the queue.
        // Only the handlers examined in this pass have their flags cleared.

        if (events[i]->GetPending() && events[i]->GetTime() == time) {
            if (!events[i]->IsTravelEvent() || (!IsAtLandmark() && !usergame->GetWagonCondition())) {
                didevent = 1;
                currentevent.extralines = 0;
                events[i]->DoEvent();
            }
            events[i]->SetPending(0);
        }
    }
    return didevent;
}
