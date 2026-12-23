// RNDEVENT.CPP. Each event reports its result to the travel window.
// FillInMessage takes a message number from the game resources. LoadString
// reads supply names in singular or plural form for those messages.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../constant.h"
#include "usergame.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"
#include "landmark.h"
#include "../trade/store_prices.h"
#include "../river/river_conditions.h"

#include "trail_event_descriptor.h"
#include "trail_event_table.h"
#include "trail_event_dialog_runtime.h"
#include "../river/rivmodel.h"
#include "graves.h"
#include "../app/window_rect.h"
#include "../app/main.h"
#include "../app/application_messages.h"
#include "../app/random.h"

// The journal describes the party in the first person. The dialog
// addresses the player in the second person.
const int firstperson = 1, secondperson = 0;

CurrentEvent CurrentEvent::currentevent;
char partname[30];

// The resource starts with a reserved word. Leave the virtual table pointer intact.
CRandomEvent::CRandomEvent(unsigned int eventid)
{
    HGLOBAL hEvent;
    HRSRC evres;
    const BYTE *lpEvent;
    DWORD rsize;

    evres = FindResource(Main::hSuppInst, MAKEINTRESOURCE(eventid),
                         MAKEINTRESOURCE(1000));
    rsize = sizeof(CRandomEvent) - sizeof(void*);
    hEvent = LoadResource(Main::hSuppInst, evres);
    lpEvent = (const BYTE *)LockResource(hEvent);
    memcpy(&reserved, lpEvent, rsize);
    FreeResource(hEvent);
}

// Only a longer delay stops travel again. The message always describes
// the requested number of days, even if the existing delay takes priority.
void CRandomEvent::DoDelay(short days)
{
    if (CUserGame::usergame->GetRestingDays() < days) {
        CUserGame::usergame->DowngradeWagonCondition(delayed, days);
    }
    CUserMessage::usermessage.SetDelay(days);
}

// The scene has a snow variant for each sky condition. Snow selects the
// next picture and bad weather skips the first pair. Both messages refer
// to the shared buffers filled by the event handler.
void CRandomEvent::CopyDefaults()
{
    CurrentEvent::currentevent.answer = 0;
    CurrentEvent::currentevent.eventID = eventID;
    CurrentEvent::currentevent.smallbmp = littlebmp;

    CurrentEvent::currentevent.guidebookpage = guidebookpage;

    short scene = CUserGame::usergame->GetAccumsnow() != 0;
    if (CUserGame::usergame->GetWeather() != 0) {
        scene += 2;
    }

    CurrentEvent::currentevent.bigbmp = bigbmp[scene];
    CurrentEvent::currentevent.digiID = soundeffect;
    CurrentEvent::currentevent.midiID = midisound;
    unsigned int id = eventID;
    CurrentEvent::currentevent.summary =
        CUserMessage::usermessage.GetFinishedMessage(secondperson);
    CurrentEvent::currentevent.logsummary =
        CUserMessage::usermessage.GetFinishedMessage(firstperson);
    CurrentEvent::currentevent.eventnamestring = id + 600;
}

// RNDEVENT.CPP, lines 275-281. A death is reported even for the last person.
inline void CRandomEvent::TellTheUser()
{
    if (CUserGame::usergame->PeopleCount() > 0 || eventID == kPartyDeathEvent)
        SendMessageA(CurrentEvent::mainwind, OTM_TRAIL_EVENT, eventID,
                     (LPARAM)&CurrentEvent::currentevent);
}

void CRandomEvent::SetPending(int state)
{
    pending = static_cast<short>(state);
}

// Fallback for an event without a handler.
void CRandomEvent::DoEvent()
{
    CurrentEvent::currentevent.summary = OT_TEXT_EVENT_MISSING;
}

// Once the names are passed to wsprintf, its result can occupy the same space.
union DrowningMessage {
    char *drownednames[event_party_size];
    char msg[120];
};

// The event classes follow the order in the Win16 source records.
// Pack them like CRandomEvent so the extra fields start immediately
// after the resource data, without alignment gaps.
#pragma pack(push, 1)

class CBlizzard : public CRandomEvent {
public:
    CBlizzard(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Set blizzard weather and add 800 units of snow even if a longer delay is in effect.
void CBlizzard::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserMessage::usermessage.FillInMessage(720);
    CUserGame::usergame->Weather = blizzard;
    CUserGame::usergame->Accumsnow =
        static_cast<short>(CUserGame::usergame->Accumsnow + 800);

    TellTheUser();
}

class CDeadOx : public CRandomEvent {
public:
    CDeadOx(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

static inline void RemoveOx()
{
    CUserGame::usergame->SetSickOx(0);
    CUserGame::usergame->SetOxen(CUserGame::usergame->GetOxen() - 1);
    if (CUserGame::usergame->GetOxen() == 0) {
        CUserGame::usergame->DowngradeWagonCondition(needox);
    }
}

void CDeadOx::DoEvent()
{
    short needsOx;
    short condition;
    short remaining;
    CUserGame* party;
    short* wagonCondition;
    short* oxen;

    CopyDefaults();
    CUserMessage::usermessage.FillInMessage(741);
    CUserGame::usergame->SickOx = 0;

    oxen = &CUserGame::usergame->Oxen;
    party = CUserGame::usergame;
    remaining = *oxen;
    --remaining;
    wagonCondition = &party->WagonCondition;
    condition = *wagonCondition;
    needsOx = condition & needox;

    // SetOxen calls UpgradeWagonCondition when a replacement is available.
    if (needsOx != 0) {
        if (remaining > 0) {
            if (condition & needox) {
                *wagonCondition = condition ^ needox;
            }
            if (party->SickOx != 0) {
                party->SickOx = 0;
                --remaining;
            }
        }
    }

    *oxen = remaining;
    if (CUserGame::usergame->Oxen == 0) {
        CUserGame::usergame->WagonCondition |= needox;
    }

    if (CUserGame::usergame->PeopleCount() > 0 ||
        eventID == kPartyDeathEvent) {
        SendMessageA(
            CurrentEvent::mainwind,
            OTM_TRAIL_EVENT,
            static_cast<unsigned short>(eventID),
            (LPARAM)&CurrentEvent::currentevent);
    }
}

class CWellAgain : public CRandomEvent {
public:
    int people[event_party_size];
    CWellAgain(unsigned int id) : CRandomEvent(id)
    {
        memset(people, 0, sizeof people);
    }
    virtual void SetPending(int state);
    virtual void DoEvent();
};

void CWellAgain::SetPending(int state)
{
    pending = static_cast<short>(state);
    if (state == 0) {
        memset(people, 0, sizeof(people));
    }
}

// Announce each recovery separately. Clear its flag before showing the dialog.
void CWellAgain::DoEvent()
{
    CopyDefaults();
    for (short index = 0; index < event_party_size; ++index) {
        if (people[index] == 1) {
            CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[index][0]);
            CUserMessage::usermessage.FillInMessage(712);
            people[index] = 0;

            TellTheUser();
        }
    }
}

class CEatAnOx : public CRandomEvent {
public:
    int oktoask;
    CEatAnOx(unsigned int id) : CRandomEvent(id)
    {
        oktoask = 1;
    }
    virtual void DoEvent();
};

// RNDEVENT.CPP, CEatAnOx::DoEvent. The message reports the full yield
// even if the inventory reaches its 2,000-pound limit.
void CEatAnOx::DoEvent()
{
    char temp[30];
    short yield;

    CopyDefaults();
    // The player can still hunt while the party has ammunition.
    if (!oktoask || CUserGame::usergame->Bullets)
        return;

    LoadStringA(
        Main::hInstance,
        900 + (CUserGame::usergame->GetOxen() > 1),
        temp,
        sizeof temp - 1);
    wsprintfA(
        partname,
        "%d %s",
        CUserGame::usergame->GetOxen(),
        temp);

    CUserMessage::usermessage.SetSupply(partname);
    CUserMessage::usermessage.FillInMessage(716);
    CurrentEvent::currentevent.answer = kAskYesNo;
    TellTheUser();

    if (CurrentEvent::currentevent.answer == IDYES ||
        CurrentEvent::currentevent.answer == IDOK) {
        DoDelay(1);
        yield = 175 + random(100);
        CUserGame::usergame->SetPerishableFood(yield);
        RemoveOx();
        wsprintfA(partname, "%d", yield);
        CUserMessage::usermessage.FillInMessage(717);
        TellTheUser();
    } else {
        // Another death lets the party reconsider the offer.
        oktoask = 0;
    }
}

class CDeath : public CRandomEvent {
public:
    int drownedfolk[event_party_size];
    CDeath(unsigned int id) : CRandomEvent(id)
    {
        memset(drownedfolk, 0, sizeof drownedfolk);
    }
    virtual void SetPending(int state);
    virtual void DoEvent();
};

void CDeath::SetPending(int state)
{
    pending = static_cast<short>(state);
    if (state == 0) {
        memset(drownedfolk, 0, sizeof(drownedfolk));
    }
}

void CDeath::DoEvent()
{
    DrowningMessage message;
    char** name_cursor = message.drownednames;
    int drownedcount = 0;
    int i = 4;
    int* pending = &drownedfolk[4];

    do {
        if (*pending != 0) {
            *name_cursor =
                CUserGame::usergame->name[static_cast<short>(i)];
            ++name_cursor;
            ++drownedcount;
        }
        --pending;
        --i;
    } while (i >= 0);

    if (drownedcount != 0) {
        switch (drownedcount) {
        case 1:
            wsprintfA(
                message.msg,
                OT_TEXT_DROWN_ONE,
                message.drownednames[0]);
            break;
        case 2:
            wsprintfA(
                message.msg,
                OT_TEXT_DROWN_TWO,
                message.drownednames[0],
                message.drownednames[1]);
            break;
        case 3:
            wsprintfA(
                message.msg,
                OT_TEXT_DROWN_THREE,
                message.drownednames[0],
                message.drownednames[1],
                message.drownednames[2]);
            break;
        case 4:
            wsprintfA(
                message.msg,
                OT_TEXT_DROWN_FOUR,
                message.drownednames[0],
                message.drownednames[1],
                message.drownednames[2],
                message.drownednames[3]);
            break;
        case 5:
            wsprintfA(
                message.msg,
                OT_TEXT_DROWN_FIVE,
                message.drownednames[0],
                message.drownednames[1],
                message.drownednames[2],
                message.drownednames[3],
                message.drownednames[4]);
            break;
        }

        strcpy(CUserMessage::usermessage.message2ndPerson, message.msg);
        strcpy(
            CUserMessage::usermessage.message1stPerson,
            "");

        memset(
            drownedfolk,
            0,
            sizeof(drownedfolk));
    }

    CopyDefaults();
    DoDelay(1);

    TellTheUser();

    // A death lets the party reconsider a previous refusal to use an ox for food.
    CEatAnOx* slaughter = static_cast<CEatAnOx*>(
        CRandomEvent::events[kEatAnOxEvent]);
    slaughter->oktoask = 1;
}

class CDustStorm : public CRandomEvent {
public:
    CDustStorm(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CDustStorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = duststorm;
    CUserMessage::usermessage.FillInMessage(724);

    TellTheUser();
}

class CFog : public CRandomEvent {
public:
    CFog(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CFog::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = fog;
    CUserMessage::usermessage.FillInMessage(728);

    TellTheUser();
}

class CFoundFruit : public CRandomEvent {
public:
    CFoundFruit(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Add up to 20 pounds of fruit within the 2,000-pound limit for all food.
void CFoundFruit::DoEvent()
{
    short newfood = 20;
    short totalfood = static_cast<short>(
        CUserGame::usergame->Food + CUserGame::usergame->PerishableFood);

    CopyDefaults();
    if (totalfood + newfood > 2000) {
        newfood = static_cast<short>(2000 - totalfood);
    }

    CUserGame::usergame->SetPerishableFood(CUserGame::usergame->GetPerishableFood() + newfood);

    CUserMessage::usermessage.FillInMessage(732);

    TellTheUser();
}

class CNoWater : public CRandomEvent {
public:
    CNoWater(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CNoWater::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 10;
    CUserMessage::usermessage.FillInMessage(736);

    TellTheUser();
}

class CSickOx : public CRandomEvent {
public:
    CSickOx(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Farmers (occupation 4) can prevent the illness half the time.
// A second illness while an ox is sick triggers an ox death.
void CSickOx::DoEvent()
{
    short* sick_flag;

    if (CUserGame::usergame->Oxen != 0) {
        if (CUserGame::usergame->Occupation == farmer &&
            static_cast<short>(random(2)) != 0) {
            return;
        }

        sick_flag = &CUserGame::usergame->SickOx;
        if (*sick_flag != 0) {
            CRandomEvent::events[kOxDeathEvent]->DoEvent();
            return;
        }

        *sick_flag = 1;
        CopyDefaults();
        CUserMessage::usermessage.FillInMessage(740);

        TellTheUser();

        if (CUserGame::usergame->Oxen == 1) {
            CUserGame::usergame->WagonCondition |= needox;
        }
    }
}

class CThunderstorm : public CRandomEvent {
public:
    CThunderstorm(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Thunderstorms add to accumulated rainfall.
void CThunderstorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = thunderstorm;
    CUserGame::usergame->Accumrain =
        static_cast<short>(CUserGame::usergame->Accumrain + 100);
    CUserMessage::usermessage.FillInMessage(746);

    TellTheUser();
}

class CGraveSite : public CRandomEvent {
public:
    CGraveSite(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CGraveSite::DoEvent()
{
    CopyDefaults();
    CUserMessage::usermessage.FillInMessage(750);

    TellTheUser();

    CGrave::grave->seen = 1;
}

class CAbandonedWagon : public CRandomEvent {
public:
    CAbandonedWagon(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Roll separately for each supply. The message lists only what fits in the wagon.
void CAbandonedWagon::DoEvent()
{
    CSupplyList* slist = new CSupplyList;

    if (random(2) != 0) {
        slist->sl[3] =
            static_cast<short>(random(3) + 1);
    }
    if (random(2) != 0) {
        slist->sl[4] =
            static_cast<short>(random(3) + 1);
    }
    if (random(2) != 0) {
        slist->sl[5] =
            static_cast<short>(random(3) + 1);
    }
    if (random(2) != 0) {
        slist->sl[2] =
            static_cast<short>(random(21) + 20);
    }
    if (random(2) != 0) {
        slist->sl[1] =
            static_cast<short>(random(3) + 1);
    }

    CopyDefaults();
    slist->AddToWagon();
    if (slist->SomethingThere() != 0) {
        CurrentEvent::currentevent.extralines = slist->FillInSupplies("");
        CUserMessage::usermessage.FillInMessage(754);
    } else {
        CUserMessage::usermessage.FillInMessage(755);
    }

    TellTheUser();

    delete slist;
}

class CBadWater : public CRandomEvent {
public:
    CBadWater(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CBadWater::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 20;
    CUserMessage::usermessage.FillInMessage(758);

    TellTheUser();
}

class CBrokenArm : public CRandomEvent {
public:
    CBrokenArm(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// A broken arm takes 28 to 33 days to heal. Keep any longer recovery already in progress.
void CBrokenArm::DoEvent()
{
    int vic =
        CUserGame::usergame->GetVictim();
    short downtime;
    short* recovery_slot;

    CUserGame::usergame->healthcondition[vic] = broken_arm;
    downtime = static_cast<short>(random(6) + 28);
    recovery_slot = &CUserGame::usergame->healthcounter[vic];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CopyDefaults();
    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[vic][0]);
    CUserMessage::usermessage.FillInMessage(762);

    TellTheUser();
}

class CBrokenLeg : public CRandomEvent {
public:
    CBrokenLeg(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// A broken leg has its own injury code and message.
void CBrokenLeg::DoEvent()
{
    int vic =
        CUserGame::usergame->GetVictim();
    short downtime;
    short* recovery_slot;

    CUserGame::usergame->healthcondition[vic] = broken_leg;
    downtime = static_cast<short>(random(6) + 28);
    recovery_slot = &CUserGame::usergame->healthcounter[vic];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CopyDefaults();
    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[vic][0]);
    CUserMessage::usermessage.FillInMessage(766);

    TellTheUser();
}

// The repair dialog has one question and three outcomes. Declining the
// repair selects the next group of messages for using a spare or losing the part.
const int kRepairSuccess = 771, kUseSpare = 772, kNoSpare = 773, kAskRepair = 774;

short FixWagonPart(
    CRandomEvent* e,
    short spares,
    unsigned short brokepart)
{
    // Declining the repair skips three strings in the result table.
    int result_text_id = 3;
    e->CopyDefaults();
    CUserMessage::usermessage.FillInMessage(kAskRepair);
    CurrentEvent::currentevent.answer = kAskYesNo;

    e->TellTheUser();

    short chanceoffixing = 0;
    if (CurrentEvent::currentevent.answer == IDYES ||
        CurrentEvent::currentevent.answer == IDOK) {
        e->DoDelay(1);
        result_text_id = 0;
        if (CUserGame::usergame->Occupation == blacksmith ||
            CUserGame::usergame->Occupation == carpenter) {
            chanceoffixing = 75;
        } else {
            chanceoffixing = 50;
        }
    }

    if (random(100) < chanceoffixing) {
        result_text_id = kRepairSuccess;
    } else if (spares != 0) {
        --spares;
        result_text_id += kUseSpare;
    } else {
        result_text_id += kNoSpare;
        CUserGame::usergame->DowngradeWagonCondition(brokepart);
    }

    CUserMessage::usermessage.FillInMessage(result_text_id);
    e->TellTheUser();

    return spares;
}

class CBrokenAxle : public CRandomEvent {
public:
    CBrokenAxle(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CBrokenAxle::DoEvent()
{
    LoadStringA(Main::hInstance, 908,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetAxles(FixWagonPart(
        this, CUserGame::usergame->GetAxles(), needaxle));
}

class CBrokenTongue : public CRandomEvent {
public:
    CBrokenTongue(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CBrokenTongue::DoEvent()
{
    LoadStringA(Main::hInstance, 910,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetTongues(FixWagonPart(
        this, CUserGame::usergame->GetTongues(), needtongue));
}

class CBrokenWheel : public CRandomEvent {
public:
    CBrokenWheel(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CBrokenWheel::DoEvent()
{
    LoadStringA(Main::hInstance, 906,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetWheels(FixWagonPart(
        this, CUserGame::usergame->GetWheels(), needwheel));
}

class CHail : public CRandomEvent {
public:
    CHail(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Hail adds to accumulated rainfall.
void CHail::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = hail;
    CUserGame::usergame->Accumrain =
        static_cast<short>(CUserGame::usergame->Accumrain + 50);
    CUserMessage::usermessage.FillInMessage(778);

    TellTheUser();
}

class CImpassableTrail : public CRandomEvent {
public:
    CImpassableTrail(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// An impassable trail calls for a delay of one to ten days.
void CImpassableTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(10) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(780);

    TellTheUser();
}

class CIndianHelp : public CRandomEvent {
public:
    CIndianHelp(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Choose the help scene by the next landmark (lm). Accumulated snow above
// 10 selects one of two winter scenes. Every scene adds 30 pounds of food.
void CIndianHelp::DoEvent()
{
    int scene;
    int lm = CUserGame::usergame->GetNextLandmark();

    CopyDefaults();

    if (CUserGame::usergame->GetAccumsnow() <= 10) {
        // In light snow or clear weather the next landmark identifies one
        // of six stretches of trail, starting at picture index two.
        switch (lm) {
        case 0:
        case 1:
        case 2:
        case 3:
            scene = 2;
            break;

        case 4:
        case 5:
            scene = 3;
            break;

        case 6:
        case 7:
            scene = 4;
            break;

        case 8:
        case 9:
        case 10:
            scene = 5;
            break;

        case 11:
        case 12:
        case 13:
            scene = 6;
            break;

        default:
            scene = 7;
            break;
        }
    } else {
        // Deep snow uses only the first two pictures. The changeover comes
        // after landmark ten, regardless of the finer divisions above.
        if (CUserGame::usergame->GetNextLandmark() <= 10) {
            scene = 0;
        } else {
            scene = 1;
        }
    }

    // The route affects the illustration. The gift always goes into
    // the perishable part of the food supply.
    CurrentEvent::currentevent.bigbmp = bigbmp[scene];
    CUserGame::usergame->SetPerishableFood(CUserGame::usergame->GetPerishableFood() + 30);

    CUserMessage::usermessage.FillInMessage(784);

    TellTheUser();
}

class CLostOx : public CRandomEvent {
public:
    CLostOx(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// The search takes one to three days and leaves the ox count unchanged.
void CLostOx::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(3) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(788);

    TellTheUser();
}

class CLostPerson : public CRandomEvent {
public:
    CLostPerson(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Skip the search when only the leader remains. Otherwise it takes one to five days.
void CLostPerson::DoEvent()
{
    short vic;

    CopyDefaults();
    vic =
        CUserGame::usergame->GetVictim();
    if (vic != 0) {
        CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[vic][0]);

        DoDelay(
            static_cast<short>(random(5) + 1));

        CUserMessage::usermessage.FillInMessage(
            random(3) + 792);

        TellTheUser();
    }
}

class CLostTrail : public CRandomEvent {
public:
    CLostTrail(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Allow one to five days to find the trail again.
void CLostTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(5) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(796);

    TellTheUser();
}

class CNoGrass : public CRandomEvent {
public:
    CNoGrass(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// With no oxen there is no warning. The herd size selects the singular or plural noun.
void CNoGrass::DoEvent()
{
    char oxstr[10];

    if (CUserGame::usergame->Oxen != 0) {
        CopyDefaults();

        LoadStringA(
            Main::hInstance,
            (CUserGame::usergame->Oxen > 1) + 900,
            oxstr,
            sizeof oxstr - 1);

        CUserMessage::usermessage.SetSupply(oxstr);
        CUserMessage::usermessage.FillInMessage(800);

        TellTheUser();
    }
}

class CRoughTrail : public CRandomEvent {
public:
    CRoughTrail(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CRoughTrail::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 10;
    CUserMessage::usermessage.FillInMessage(804);

    TellTheUser();
}

class CSnakeBite : public CRandomEvent {
public:
    CSnakeBite(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Record a snake bite and keep the longer of the current recovery and a new 9 to 12 days.
void CSnakeBite::DoEvent()
{
    short vic;
    int member_index32;
    short downtime;
    short* recovery_slot;

    CopyDefaults();
    vic =
        CUserGame::usergame->GetVictim();
    downtime = static_cast<short>(random(4) + 9);
    member_index32 = vic;
    CUserGame::usergame->healthcondition[member_index32] = snake_bite;
    recovery_slot = &CUserGame::usergame->healthcounter[member_index32];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[member_index32][0]);
    CUserMessage::usermessage.FillInMessage(808);

    TellTheUser();
}

class CSnowBound : public CRandomEvent {
public:
    CSnowBound(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Being snowbound delays travel by up to ten days without changing the snow depth.
void CSnowBound::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(10) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(812);

    TellTheUser();
}

class CSpoiledMeat : public CRandomEvent {
public:
    CSpoiledMeat(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Ten percent of perishable food spoils. Skip the message if the loss rounds down to zero.
void CSpoiledMeat::DoEvent()
{
    char temp[40];
    char foodstr[40];
    short spoils = static_cast<short>((CUserGame::usergame->PerishableFood * 10) / 100);

    if (spoils != 0) {
        short remaining_hunting_food =
            static_cast<short>(CUserGame::usergame->PerishableFood - spoils);
        if (CUserGame::usergame->Food + remaining_hunting_food > 2000) {
            CUserGame::usergame->PerishableFood =
                static_cast<short>(2000 - CUserGame::usergame->Food);
        } else {
            CUserGame::usergame->PerishableFood = remaining_hunting_food;
        }

        CopyDefaults();
        LoadStringA(
            Main::hInstance,
            (spoils > 1) + 912,
            temp,
            sizeof temp - 1);
        wsprintfA(
            foodstr,
            "%d %s",
            static_cast<int>(spoils),
            temp);
        CUserMessage::usermessage.SetSupply(foodstr);
        CUserMessage::usermessage.FillInMessage(816);

        TellTheUser();
    }
}

class CWrongTrail : public CRandomEvent {
public:
    CWrongTrail(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Taking the wrong trail costs one to five days. The wagon keeps its position.
void CWrongTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(5) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(820);

    TellTheUser();
}

class CSickPerson : public CRandomEvent {
public:
    CSickPerson(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// A new illness sets a recovery counter of 9 to 11 days. A second illness
// queues a death unless a fort or a doctor saves the sick companion.
// vic starts as the party index and later holds the remaining days.
void CSickPerson::DoEvent()
{
    int already_ill = 0;
    short vic;
    short disease;
    int member_index;
    int strid;
    short* illness_slot;
    short old_illness;
    short chanceofsaving;

    CopyDefaults();
    vic = CUserGame::usergame->GetVictim();
    disease = static_cast<short>(random(6) + 1);
    member_index = vic;
    // The first six messages announce illness. The next six describe
    // the fatal outcome for the same diseases.
    strid = disease + 699;

    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[member_index][0]);

    illness_slot = &CUserGame::usergame->healthcondition[member_index];
    old_illness = *illness_slot;
    if (old_illness != 0) {
        int AtFort;

        already_ill = 1;
        // A fort only counts after arrival. While still on the road the
        // party must rely on the leader being a doctor.
        if (CUserGame::usergame->MilesToNext != 0 ||
            CLandmark::landmark->GetLandmarkType() != 2) {
            AtFort = 0;
        } else {
            AtFort = 1;
        }

        // Only companions can be saved here. A broken leg or arm gives a
        // 50 percent chance, compared with 30 percent for other conditions.
        if (vic != 0 &&
            (AtFort != 0 || CUserGame::usergame->Occupation == doctor)) {
            if (old_illness == 7 || old_illness == 8) {
                chanceofsaving = 50;
            } else {
                chanceofsaving = 30;
            }

            if (random(100) < chanceofsaving) {
                CUserMessage::usermessage.FillInMessage(713);

                TellTheUser();

                // Keep the existing condition. With fewer than three days left,
                // recovery may take up to two extra days.
                vic = CUserGame::usergame->healthcounter[member_index];
                if (vic >= 3) {
                    return;
                }

                {
                    short updated_recovery_days =
                        static_cast<short>(
                            random(3) + vic);
                    CUserGame::usergame->healthcounter[member_index] =
                        updated_recovery_days;
                }
                return;
            }
        }
    } else {
        *illness_slot = disease;
        CUserGame::usergame->healthcounter[member_index] =
            static_cast<short>(random(3) + 9);
    }

    if (already_ill != 0) {
        strid += 6;
        // Cap group health at 105. If the leader dies, close the journal
        // on the following day.
        CUserGame::usergame->healthcondition[member_index] = CUserGame::kDead;
        if (CUserGame::usergame->GroupHealth > 105) {
            CUserGame::usergame->GroupHealth = 105;
        }

        if (vic == 0) {
            CUserMessage::usermessage.EndOfJournal = 1;
            CUserGame::usergame->LogTime = CUserGame::usergame->SimTime;
            CUserGame::usergame->LogTime.NextDay();
        }
    }

    CUserMessage::usermessage.FillInMessage(
        strid);

    if (already_ill != 0) {
        // The pending death event takes over the announcement. Returning
        // here avoids reporting the same outcome twice.
        CRandomEvent::events[kPartyDeathEvent]->SetPending(1);
        return;
    }

    TellTheUser();
}

class CThief : public CRandomEvent {
public:
    CThief(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

void CThief::DoEvent()
{
    char itemname[40];
    char ItemAndQty[40];
    int thwarted = 0;
    short item;
    CSupplyList* slist = new CSupplyList;

    switch (static_cast<short>(random(4))) {
    case 0:
        {
            short* stolen_oxen = slist->sl;
            *stolen_oxen =
                static_cast<short>(random(
                    CUserGame::usergame->Oxen) + 1);
            item = 0;
            if (random(4) == 0) {
                CUserGame::usergame->SickOx = 0;
            }
            if (CUserGame::usergame->Oxen == *stolen_oxen) {
                CUserGame::usergame->SickOx = 0;
                CUserGame::usergame->WagonCondition |= needox;
            }
        }
        break;

    case 1:
        {
            short amount =
                static_cast<short>(random(
                    CUserGame::usergame->Clothing) + 1);
            slist->sl[1] = amount;
            item = 1;
        }
        break;

    case 2:
        item = 2;
        slist->sl[2] =
            static_cast<short>(random(100) + 1);
        break;

    case 3:
        item = 6;
        slist->sl[6] =
            static_cast<short>(random(100) + 1);
        break;
    }

    slist->TakeFromWagon();
    // If the chosen item was already gone, steal whole dollars instead.
    if (slist->SomethingThere() == 0) {
        item = 7;
        slist->sl[7] =
            static_cast<short>(random(100) + 1);
        slist->TakeFromWagon();
        // The game refunds one dollar if the new balance is under a dollar.
        if (CUserGame::usergame->Money < 100) {
            --slist->sl[7];
            CUserGame::usergame->Money += 100;
            if (slist->sl[7] < 1) {
                thwarted = 1;
            }
        }
    }

    if (thwarted == 0) {
        CopyDefaults();
        LoadStringA(
            Main::hInstance,
            (slist->sl[item] > 1) + 900 + item * 2,
            itemname,
            sizeof itemname - 1);
        wsprintfA(
            ItemAndQty,
            "%d %s",
            static_cast<int>(slist->sl[item]),
            itemname);
        CUserMessage::usermessage.SetSupply(ItemAndQty);
        CUserMessage::usermessage.FillInMessage(824);
        TellTheUser();
    }

    delete slist;
}

class CWagonFire : public CRandomEvent {
public:
    CWagonFire(unsigned int id) : CRandomEvent(id) {}
    virtual void DoEvent();
};

// Each kind of supply can lose anything from zero to the full stock.
// Report the fire only if something was lost.
void CWagonFire::DoEvent()
{
    CSupplyList* slist = new CSupplyList;

    if (random(2) != 0) {
        slist->sl[3] =
            static_cast<short>(random(
                CUserGame::usergame->GetWheels() + 1));
    }
    if (random(2) != 0) {
        slist->sl[6] =
            static_cast<short>(random(
                CUserGame::usergame->GetTotalFood() + 1));
    }
    if (random(2) != 0) {
        slist->sl[4] =
            static_cast<short>(random(
                CUserGame::usergame->GetAxles() + 1));
    }
    if (random(2) != 0) {
        slist->sl[5] =
            static_cast<short>(random(
                CUserGame::usergame->GetTongues() + 1));
    }
    if (random(2) != 0) {
        slist->sl[2] =
            static_cast<short>(random(
                CUserGame::usergame->GetBullets() + 1));
    }
    if (random(2) != 0) {
        slist->sl[1] =
            static_cast<short>(random(
                CUserGame::usergame->GetClothing() + 1));
    }

    CopyDefaults();
    slist->TakeFromWagon();
    if (slist->SomethingThere() != 0) {
        CurrentEvent::currentevent.extralines = slist->FillInSupplies("");
        CUserMessage::usermessage.FillInMessage(828);

        TellTheUser();
    }

    delete slist;
}
#pragma pack(pop)

// CUserGame::NewGame clears this inclusive range.
const short EventRange::firstevent = kPartyDeathEvent;
const short EventRange::lastevent = kSickPersonEvent;

// Resource IDs double as queue indices. Build one handler for each ID.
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

// Release the daily event table's 34 objects. Slot zero is unused.
// Handlers have no destructor work. The game releases each allocation
// directly through the non-virtual base pointer.
void cleanupevents()
{
    CRandomEvent** event_object = &CRandomEvent::events[kPartyDeathEvent];

    do {
        CRandomEvent* object = *event_object;
        ++event_object;
        ::operator delete(object);
    } while (event_object <= &CRandomEvent::events[kSickPersonEvent]);
}

void SetEvent(short e)
{
    CRandomEvent::events[e]->SetPending(1);
}

void ClearEvent(short e)
{
    CRandomEvent::events[e]->SetPending(0);
}

// A single notification can cover several recoveries or drownings.
// Remember the party member separately from the pending flag.
void SetWellEvent(short v)
{
    CRandomEvent::events[kWellAgainEvent]->SetPending(1);
    static_cast<CWellAgain*>(CRandomEvent::events[kWellAgainEvent])->people[v] = 1;
}

void SetDrowningEvent(short v)
{
    CRandomEvent::events[kPartyDeathEvent]->SetPending(1);
    static_cast<CDeath*>(CRandomEvent::events[kPartyDeathEvent])->drownedfolk[v] = 1;
}

// Queue one of three equally likely wagon failures for the event handler.
void BreakAPart()
{
    switch (random(3)) {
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

// Mark the events due today. Several events can be pending together.
// The order of the tests determines which ones consume random draws.
void DaysEvents()
{
    // Months start at zero. The landmark table uses type 2 for forts.
    const int fort = 2, may = 4, september = 8;

    // Each chance is a count out of 1,000. Consecutive tests draw
    // independently, so a day can put several events in the queue.
    const int scale = 1000;
    const int snakeChance = 7, spoilageChance = 100;
    const int helpChance = 50, fruitChance = 40;
    const int stormChance = 150, fogOrHailChance = 60;
    const int wrongTurnChance = 20, badTrailChance = 50;
    const int earlyMishapChance = 40, lateMishapChance = 70;
    const int lossChance = 10, wagonOrThiefChance = 10, dryCampChance = 500;

    int WagonStopped;
    int StormPending;
    int BrokenPart = 0;
    int AfterFortHall = CUserGame::usergame->GetNextLandmark() > fort_hall;
    int weather;
    int temperature;
    int weight;
    long chanceofbreak;

    if (CUserGame::usergame->GetAccumsnow() > 3000) {
        SetEvent(kSnowBoundEvent);
    }

    if (CUserGame::usergame->GetTemperature() >= warm) {
        if (random(scale) < snakeChance) {
            SetEvent(kSnakeBiteEvent);
        }
        if (random(scale) < spoilageChance) {
            SetEvent(kSpoiledMeatEvent);
        }
    }

    if (CUserGame::usergame->GetTotalFood() == 0 && random(scale) < helpChance) {
        SetEvent(kIndianHelpEvent);
    }

    if (CUserGame::usergame->MilesToNextLandmark() > 0 ||
        CLandmark::landmark->GetLandmarkType() != fort) {
        int month = CUserGame::usergame->SimTime.GetMonth();
        if (month >= may && month <= september &&
            random(scale) < fruitChance) {
            SetEvent(kFoundFruitEvent);
        }
    }

    if (CUserGame::usergame->GetRestingDays() > 0 || CUserGame::usergame->GetWagonCondition() != 0) {
        WagonStopped = 1;
    } else {
        WagonStopped = 0;
    }

    weather = CUserGame::usergame->GetWeather();
    temperature = CUserGame::usergame->GetTemperature();
    if (weather == veryrainy || weather == snowy || weather == verysnowy ||
        weather == thunderstorm || weather == blizzard || weather == hail ||
        temperature == cold || temperature == verycold) {
        // Even a stopped wagon consumes this storm roll.
        if (random(scale) < stormChance && !WagonStopped) {
            if (CUserGame::usergame->GetAccumrain() < 5 &&
                CUserGame::usergame->GetAccumsnow() == 0 &&
                CUserGame::usergame->GetNextLandmark() > fort_kearney &&
                CUserGame::usergame->GetNextLandmark() <= snake_river) {
                SetEvent(kDustStormEvent);
            } else {
                if (temperature == verycold || temperature == cold) {
                    SetEvent(kBlizzardEvent);
                }
                if (temperature == veryhot || temperature == hot) {
                    SetEvent(kThunderstormEvent);
                }
            }
        }
    }

    if (CRandomEvent::events[kDustStormEvent]->GetPending() != 0 ||
        CRandomEvent::events[kBlizzardEvent]->GetPending() != 0 ||
        CRandomEvent::events[kThunderstormEvent]->GetPending() != 0) {
        StormPending = 1;
    } else {
        StormPending = 0;
    }

    if (!StormPending && !WagonStopped &&
        random(scale) < fogOrHailChance) {
        if (temperature < veryhot && !AfterFortHall) {
            SetEvent(kFogEvent);
        }
        if (temperature == veryhot && AfterFortHall) {
            SetEvent(kHailEvent);
        }
    }

    if (random(scale) < wrongTurnChance) {
        if (random(scale) < 500) {
            SetEvent(kLostTrailEvent);
        } else {
            SetEvent(kWrongTrailEvent);
        }
    }

    if (AfterFortHall && random(scale) < badTrailChance) {
        if (random(scale) < 500) {
            SetEvent(kRoughTrailEvent);
        } else {
            SetEvent(kImpassableTrailEvent);
        }
    }

    chanceofbreak = AfterFortHall ? lateMishapChance : earlyMishapChance;
    if (random(scale) < (short)chanceofbreak) {
        switch (random(3)) {
        case 0:
            if (random(scale) < 500) {
                SetEvent(kBrokenArmEvent);
            } else {
                SetEvent(kBrokenLegEvent);
            }
            break;
        case 1:
            SetEvent(kSickOxEvent);
            break;
        case 2:
            BrokenPart = 1;
            BreakAPart();
            break;
        }
    }

    weight = CUserGame::usergame->GetWagonWeight();
    // Overloading gives each of two mishaps another chance, capped at
    // 500 per thousand. Skip the draw if that mishap is already marked.
    if (weight > 2750) {
        chanceofbreak = ((weight * 4 - 11000) * 125) / 1580;
        if (chanceofbreak > 500) {
            chanceofbreak = 500;
        }

        if (!BrokenPart &&
            random(scale) < (short)chanceofbreak) {
            BreakAPart();
        }
        if (CRandomEvent::events[kSickOxEvent]->GetPending() == 0 &&
            random(scale) < (short)chanceofbreak) {
            SetEvent(kSickOxEvent);
        }
    }

    if (random(scale) < lossChance) {
        switch (random(3)) {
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

    if (random(scale) < wagonOrThiefChance) {
        if (random(scale) < 500) {
            SetEvent(kAbandonedWagonEvent);
        } else {
            SetEvent(kThiefEvent);
        }
    }

    if (CUserGame::usergame->GetAccumrain() <= 10 &&
        random(scale) < dryCampChance) {
        if (random(scale) < 400) {
            SetEvent(kNoGrassEvent);
        } else if (random(scale) < 400) {
            SetEvent(kNoWaterEvent);
        } else {
            SetEvent(kBadWaterEvent);
        }
    }

    if (CUserGame::usergame->MilesToNextLandmark() > 0 ||
        CLandmark::landmark->GetLandmarkType() != fort) {
        // At a fort the party skips this illness roll. Elsewhere the
        // risk rises in steps of one chance in sixty.
        int sicknessChance = CUserGame::usergame->GetGroupHealth() / 15 + 1;
        int roll = random(60);
        if (sicknessChance > roll) {
            SetEvent(kSickPersonEvent);
        }
    }
}

int IsAtLandmark();

// Clear each event due now, including travel events blocked by a stop.
// The return value tells the caller whether any event handler ran.
int GenerateRandomEvents(HWND hwnd, unsigned int time)
{
    int didevent = 0;
    CurrentEvent::mainwind = hwnd;
    for (short i = kPartyDeathEvent; i <= kSickPersonEvent; ++i) {
        if (CRandomEvent::events[i]->GetPending() && CRandomEvent::events[i]->GetTime() == time) {
            if (!CRandomEvent::events[i]->IsTravelEvent() ||
                (!IsAtLandmark() && !CUserGame::usergame->GetWagonCondition())) {
                CurrentEvent::currentevent.extralines = 0;
                didevent = 1;
                CRandomEvent::events[i]->DoEvent();
            }
            CRandomEvent::events[i]->SetPending(0);
        }
    }

    return didevent;
}
