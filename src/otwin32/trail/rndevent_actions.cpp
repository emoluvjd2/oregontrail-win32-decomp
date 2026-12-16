// RNDEVENT.CPP. Each event reports its result to the travel window.
#include <windows.h>
#include <string.h>
#include "rndevent.h"
#include "eventapi.h"
#include "usergame.h"
#include "landmark.h"
#include "graves.h"
#include "trail_event_table.h"
#include "trail_event_dialog_runtime.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"
#include "../app/main.h"
#include "../app/application_messages.h"
#include "../app/random.h"

int IsAtLandmark();

CurrentEvent CurrentEvent::currentevent;
char partname[30];

// RNDEVENT.CPP, lines 275-281. A death is reported even for the last person.
inline void CRandomEvent::TellTheUser()
{
    if (CUserGame::usergame->PeopleCount() > 0 || eventID == 1)
        SendMessageA(CurrentEvent::mainwind, OTM_TRAIL_EVENT, eventID,
                     (LPARAM)&CurrentEvent::currentevent);
}

short FixWagonPart(
    CRandomEvent* e,
    short spares,
    unsigned short brokepart)
{
    // Declining the repair skips three strings in the result table.
    int result_text_id = 3;
    e->CopyDefaults();
    CUserMessage::usermessage.FillInMessage(0x306);
    CurrentEvent::currentevent.answer = kAskYesNo;

    e->TellTheUser();

    short chanceoffixing = 0;
    if (CurrentEvent::currentevent.answer == IDYES ||
        CurrentEvent::currentevent.answer == IDOK) {
        e->DoDelay(1);
        result_text_id = 0;
        if (CUserGame::usergame->Occupation == 1 ||
            CUserGame::usergame->Occupation == 2) {
            chanceoffixing = 75;
        } else {
            chanceoffixing = 50;
        }
    }

    if (random(100) < chanceoffixing) {
        result_text_id = 0x303;
    } else if (spares != 0) {
        --spares;
        result_text_id += 0x304;
    } else {
        result_text_id += 0x305;
        CUserGame::usergame->DowngradeWagonCondition(brokepart);
    }

    CUserMessage::usermessage.FillInMessage(result_text_id);
    e->TellTheUser();

    return spares;
}

static inline void RemoveOx()
{
    CUserGame::usergame->SetSickOx(0);
    CUserGame::usergame->SetOxen(CUserGame::usergame->GetOxen() - 1);
    if (CUserGame::usergame->GetOxen() == 0) {
        CUserGame::usergame->DowngradeWagonCondition(needox);
    }
}

// RNDEVENT.CPP, CEatAnOx::DoEvent. The message reports the full yield
// even if the inventory reaches its 2,000-pound limit.
void CEatAnOx::DoEvent()
{
    char temp[30];

    CopyDefaults();
    if (!oktoask || CUserGame::usergame->GetBullets())
        return;

    LoadStringA(
        Main::hInstance,
        900 + (CUserGame::usergame->GetOxen() > 1),
        temp,
        29);
    wsprintfA(
        partname,
        "%d %s",
        CUserGame::usergame->GetOxen(),
        temp);

    CUserMessage::usermessage.SetSupply(partname);
    CUserMessage::usermessage.FillInMessage(716);
    CurrentEvent::currentevent.answer = kAskYesNo;
    TellTheUser();

    if (CurrentEvent::currentevent.answer != IDYES &&
        CurrentEvent::currentevent.answer != IDOK) {
        oktoask = 0;
        return;
    }

    DoDelay(1);

    short yield = 175 + random(100);
    CUserGame::usergame->SetPerishableFood(yield);
    RemoveOx();

    wsprintfA(partname, "%d", yield);
    CUserMessage::usermessage.FillInMessage(717);

    TellTheUser();
}

// Set blizzard weather and add 800 units of snow even if a longer delay is in effect.
void CBlizzard::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserMessage::usermessage.FillInMessage(0x2d0);
    CUserGame::usergame->Weather = 8;
    CUserGame::usergame->Accumsnow =
        static_cast<short>(CUserGame::usergame->Accumsnow + 0x320);

    TellTheUser();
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
        eventID == 1) {
        SendMessageA(
            CurrentEvent::mainwind,
            OTM_TRAIL_EVENT,
            static_cast<unsigned short>(eventID),
            (LPARAM)&CurrentEvent::currentevent);
    }
}

// Emits pending "party member is well again" messages and clears each member's
// queued recovery flag.
void CWellAgain::DoEvent()
{
    CopyDefaults();
    for (short index = 0; index < event_party_size; ++index) {
        if (people[index] == 1) {
            CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[index][0]);
            CUserMessage::usermessage.FillInMessage(0x2c8);
            people[index] = 0;

            TellTheUser();
        }
    }
}

void CDeath::DoEvent()
{
    // Once wsprintf has read the pointers, the message can reuse their storage.
    union {
        char* drownednames[event_party_size];
        char msg[120];
    } message;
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
        CRandomEvent::events[4]);
    slaughter->oktoask = 1;
}

void CDustStorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = 10;
    CUserMessage::usermessage.FillInMessage(0x2d4);

    TellTheUser();
}

void CFog::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = 11;
    CUserMessage::usermessage.FillInMessage(0x2d8);

    TellTheUser();
}

// Add up to 20 pounds of fruit within the 2,000-pound limit for all food.
void CFoundFruit::DoEvent()
{
    short newfood = 20;
    short totalfood = static_cast<short>(
        CUserGame::usergame->GetFood() + CUserGame::usergame->GetPerishableFood());

    CopyDefaults();
    if (totalfood + newfood > 2000) {
        newfood = static_cast<short>(2000 - totalfood);
    }

    CUserGame::usergame->SetPerishableFood(CUserGame::usergame->GetPerishableFood() + newfood);

    CUserMessage::usermessage.FillInMessage(0x2dc);

    TellTheUser();
}

void CNoWater::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 10;
    CUserMessage::usermessage.FillInMessage(0x2e0);

    TellTheUser();
}

// Farmers (occupation 4) can prevent the illness half the time.
// A second illness while an ox is sick triggers an ox death.
void CSickOx::DoEvent()
{
    short* sick_flag;

    if (CUserGame::usergame->Oxen != 0) {
        if (CUserGame::usergame->Occupation == 4 &&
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
        CUserMessage::usermessage.FillInMessage(0x2e4);

        TellTheUser();

        if (CUserGame::usergame->Oxen == 1) {
            CUserGame::usergame->WagonCondition |= needox;
        }
    }
}

// Thunderstorms add to accumulated rainfall.
void CThunderstorm::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = 7;
    CUserGame::usergame->Accumrain =
        static_cast<short>(CUserGame::usergame->Accumrain + 100);
    CUserMessage::usermessage.FillInMessage(0x2ea);

    TellTheUser();
}

void CGraveSite::DoEvent()
{
    CopyDefaults();
    CUserMessage::usermessage.FillInMessage(0x2ee);

    TellTheUser();

    CGrave::grave->seen = 1;
}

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
        CUserMessage::usermessage.FillInMessage(0x2f2);
    } else {
        CUserMessage::usermessage.FillInMessage(0x2f3);
    }

    TellTheUser();

    delete slist;
}

void CBadWater::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 20;
    CUserMessage::usermessage.FillInMessage(0x2f6);

    TellTheUser();
}

// A broken arm takes 28 to 33 days to heal. Keep any longer recovery already in progress.
void CBrokenArm::DoEvent()
{
    int vic =
        CUserGame::usergame->GetVictim();
    short downtime;
    short* recovery_slot;

    CUserGame::usergame->healthcondition[vic] = 8;
    downtime = static_cast<short>(random(6) + 0x1c);
    recovery_slot = &CUserGame::usergame->healthcounter[vic];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CopyDefaults();
    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[vic][0]);
    CUserMessage::usermessage.FillInMessage(0x2fa);

    TellTheUser();
}

// A broken leg has its own injury code and message.
void CBrokenLeg::DoEvent()
{
    int vic =
        CUserGame::usergame->GetVictim();
    short downtime;
    short* recovery_slot;

    CUserGame::usergame->healthcondition[vic] = 7;
    downtime = static_cast<short>(random(6) + 0x1c);
    recovery_slot = &CUserGame::usergame->healthcounter[vic];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CopyDefaults();
    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[vic][0]);
    CUserMessage::usermessage.FillInMessage(0x2fe);

    TellTheUser();
}

void CBrokenAxle::DoEvent()
{
    LoadStringA(Main::hInstance, 0x38c,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetAxles(FixWagonPart(
        this, CUserGame::usergame->Axles, needaxle));
}

void CBrokenTongue::DoEvent()
{
    LoadStringA(Main::hInstance, 0x38e,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetTongues(FixWagonPart(
        this, CUserGame::usergame->Tongues, needtongue));
}

void CBrokenWheel::DoEvent()
{
    LoadStringA(Main::hInstance, 0x38a,
        partname, sizeof partname - 1);
    CUserMessage::usermessage.SetSupply(partname);
    CUserGame::usergame->SetWheels(FixWagonPart(
        this, CUserGame::usergame->Wheels, needwheel));
}

// Hail adds to accumulated rainfall.
void CHail::DoEvent()
{
    CopyDefaults();
    DoDelay(1);
    CUserGame::usergame->Weather = 9;
    CUserGame::usergame->Accumrain =
        static_cast<short>(CUserGame::usergame->Accumrain + 50);
    CUserMessage::usermessage.FillInMessage(0x30a);

    TellTheUser();
}

// An impassable trail calls for a delay of one to ten days.
void CImpassableTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(10) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(0x30c);

    TellTheUser();
}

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
            (spoils > 1) + 0x390,
            temp,
            0x27);
        wsprintfA(
            foodstr,
            "%d %s",
            static_cast<int>(spoils),
            temp);
        CUserMessage::usermessage.SetSupply(foodstr);
        CUserMessage::usermessage.FillInMessage(0x330);

        TellTheUser();
    }
}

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

    CUserMessage::usermessage.FillInMessage(0x310);

    TellTheUser();
}

// The search takes one to three days and leaves the ox count unchanged.
void CLostOx::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(3) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(0x314);

    TellTheUser();
}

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
            random(3) + 0x318);

        TellTheUser();
    }
}

// Allow one to five days to find the trail again.
void CLostTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(5) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(0x31c);

    TellTheUser();
}

// With no oxen there is no warning. The herd size selects the singular or plural noun.
void CNoGrass::DoEvent()
{
    char oxstr[12];

    if (CUserGame::usergame->Oxen != 0) {
        CopyDefaults();

        LoadStringA(
            Main::hInstance,
            (CUserGame::usergame->Oxen > 1) + 0x384,
            oxstr,
            9);

        CUserMessage::usermessage.SetSupply(oxstr);
        CUserMessage::usermessage.FillInMessage(0x320);

        TellTheUser();
    }
}

void CRoughTrail::DoEvent()
{
    CopyDefaults();
    CUserGame::usergame->healthrisk = 10;
    CUserMessage::usermessage.FillInMessage(0x324);

    TellTheUser();
}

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
    CUserGame::usergame->healthcondition[member_index32] = 9;
    recovery_slot = &CUserGame::usergame->healthcounter[member_index32];
    if (*recovery_slot < downtime) {
        *recovery_slot = downtime;
    }

    CUserMessage::usermessage.SetEntity(&CUserGame::usergame->name[member_index32][0]);
    CUserMessage::usermessage.FillInMessage(0x328);

    TellTheUser();
}

// Being snowbound delays travel by up to ten days without changing the snow depth.
void CSnowBound::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(10) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(0x32c);

    TellTheUser();
}

// Taking the wrong trail costs one to five days. The wagon keeps its position.
void CWrongTrail::DoEvent()
{
    short delay_days;

    CopyDefaults();
    delay_days = static_cast<short>(random(5) + 1);
    DoDelay(delay_days);
    CUserMessage::usermessage.FillInMessage(0x334);

    TellTheUser();
}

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
    strid = disease + 0x2bb;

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
            (AtFort != 0 || CUserGame::usergame->Occupation == 3)) {
            if (old_illness == 7 || old_illness == 8) {
                chanceofsaving = 0x32;
            } else {
                chanceofsaving = 0x1e;
            }

            if (random(100) < chanceofsaving) {
                CUserMessage::usermessage.FillInMessage(0x2c9);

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
        // Condition 15 marks death. Cap group health at 105 and, for the
        // leader, close the journal on the following day.
        CUserGame::usergame->healthcondition[member_index] = 0x0f;
        if (CUserGame::usergame->GroupHealth > 0x69) {
            CUserGame::usergame->GroupHealth = 0x69;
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
            0x27);
        wsprintfA(
            ItemAndQty,
            "%d %s",
            static_cast<int>(slist->sl[item]),
            itemname);
        CUserMessage::usermessage.SetSupply(ItemAndQty);
        CUserMessage::usermessage.FillInMessage(0x338);
        TellTheUser();
    }

    delete slist;
}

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
        CUserMessage::usermessage.FillInMessage(0x33c);

        TellTheUser();
    }

    delete slist;
}

// Clear each event due now, including travel events blocked by a stop.
// The return value tells the caller whether any event handler ran.
int GenerateRandomEvents(HWND hwnd, unsigned int time)
{
    int didevent = 0;
    CurrentEvent::mainwind = hwnd;
    for (short i = 1; i <= 34; ++i) {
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
