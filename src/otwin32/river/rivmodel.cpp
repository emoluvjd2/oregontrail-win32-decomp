// RIVMODEL.CPP
#define WIN32_LEAN_AND_MEAN
#define WINVER 0x030a
#include <windows.h>
#include "../app/main.h"
#include "../app/gendlg.h"
#include "../app/random.h"
#include "river_conditions.h"
#include "rivmodel.h"
#include "../trail/eventapi.h"
#include "../trail/usermsg.h"
#include "../trail/trail_event_dialog_runtime.h"
#include "../trade/trade_adjustment_list.h"

enum { ox = 0, clothes, bullet, wheel, axle, tongue, food };
enum { people = 8 };
enum { peoplemax = 5 };

static short safetyfactor, crossingmethod, delaydays;
short RiverModel::crossinganimation;

// Check the chosen crossing and collect any fare or guide fee. Return the
// preparation time in days, or -1 to let the player choose again. Depth
// is in tenths of a foot. A guide chooses a ford below 2.5 feet.
short __stdcall SetupRiverCrossing(HWND hWnd, short method)
{
    char title[60];
    char msg2[152];
    char msg[152];
    short guidewage;
    int response;

    crossingmethod = method;
    safetyfactor = 1;
    delaydays = 0;

    LoadStringA(Main::hInstance, static_cast<unsigned int>(method + 901), title, sizeof title);

    if (CLandmark::landmark->GetLandmarkType() != 1) {
        return 0;
    }

    switch (method) {
    case ford:
        return 0;

    case caulk:
        // Floating a sealed wagon takes a day to prepare and requires at
        // least 1.5 feet of water. The ferry needs 2.5 feet.
        if (CLandmark::landmark->GetRiverDepth() < 15) {
            OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x40a), title, MB_OK);
            return -1;
        }
        return 1;

    case ferry:
        if (CLandmark::landmark->GetRiverDepth() < 25) {
            OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x418), title, MB_OK);
            return -1;
        }

        // Quote a wait of one to six days. Only collect the five-dollar
        // fare in cents once the player agrees and can afford it.
        delaydays = static_cast<short>(random(6) + 1);
        CUserMessage::usermessage.SetDelay(delaydays);

        if (OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x419), title, MB_YESNO) == IDNO) {
            return -1;
        }

        if (CUserGame::usergame->GetMoney() < 500) {
            OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x41a), title, MB_OK);
            return -1;
        }

        CUserGame::usergame->SetMoney(CUserGame::usergame->GetMoney() - 500);
        return delaydays;

    case guide:
        // A guide asks for two or three sets of clothing. Reuse the quoted
        // amount for the inventory check and the eventual payment.
        guidewage = static_cast<short>(random(2) + 2);
        LoadStringA(Main::hInstance, 0x387, msg2, 0x27);
        wsprintfA(msg, "%d %s", static_cast<int>(guidewage), msg2);
        CUserMessage::usermessage.SetSupply(msg);

        if (CUserGame::usergame->GetClothing() < guidewage) {
            OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x429), title, MB_OK);
            return -1;
        }

        if (OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x428), title, MB_YESNO) == IDNO) {
            return -1;
        }

        CUserGame::usergame->SetClothing(CUserGame::usergame->GetClothing() - guidewage);
        safetyfactor = 5;

        // The guide chooses the actual crossing. A shallow ford starts
        // immediately, while sealing the wagon takes one day.
        if (CLandmark::landmark->GetRiverDepth() < 25) {
            crossingmethod = ford;
            delaydays = 0;
            response = 0x42a;
        } else {
            crossingmethod = caulk;
            delaydays = 1;
            response = 0x42b;
        }

        OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(response), title, MB_OK);
        return delaydays;

    case waitandsee:
        OTMessageBox(hWnd, CUserMessage::usermessage.FillInMessage(0x430), title, MB_OK);
        return 1;

    default:
        return 0;
    }
}

int LoseSupplies(short probability, CSupplyList* slist)
{
    int i;
    char d[10];  // Text following each name in the list of drownings.

    LoadStringA(Main::hInstance, 943, d, sizeof d);
    if (random(100) < probability)
        slist->sl[clothes] = random(CUserGame::usergame->GetClothing() + 1);
    if (random(100) < probability)
        slist->sl[bullet] = random(CUserGame::usergame->GetBullets() + 1);
    if (random(100) < probability)
        slist->sl[wheel] = random(CUserGame::usergame->GetWheels() + 1);
    if (random(100) < probability)
        slist->sl[axle] = random(CUserGame::usergame->GetAxles() + 1);
    if (random(100) < probability)
        slist->sl[tongue] = random(CUserGame::usergame->GetTongues() + 1);
    if (random(100) < probability)
        slist->sl[food] = random(CUserGame::usergame->GetTotalFood() + 1);

    slist->TakeFromWagon();
    CurrentEvent::currentevent.extralines = slist->FillInSupplies(d);
    for (i = people; i < people + peoplemax; ++i) {
        if (slist->sl[i])
            SetDrowningEvent(i - people);
    }
    return slist->SomethingThere();
}

// Roll once for each ox in the original team. Even a single loss clears
// the sickness flag for the whole team.
void LoseOxen(short probability, CSupplyList* slist)
{
    short i;
    for (i = 0; i < CUserGame::usergame->GetOxen(); ++i) {
        if (random(100) < probability) {
            ++slist->sl[ox];
            CUserGame::usergame->SetSickOx(0);
        }
    }
}

// Only risk the leader if the other members are dead or marked.
void LosePeople(short probability, CSupplyList* slist)
{
    int killTheLeader = 1;
    short i;

    for (i = people + 1; i < people + peoplemax; ++i) {
        if (random(100) < probability)
            slist->sl[i] = 1;
    }

    for (i = people + 1; i < people + peoplemax; ++i) {
        if (CUserGame::usergame->GetHealthCondition(i - people) != CUserGame::kDead &&
            slist->sl[i] != 1)
            killTheLeader = 0;
    }

    if (killTheLeader && random(100) < probability)
        slist->sl[people] = 1;
}

// Choose the ford animation and return the result message ID. Depths
// from 2.5 to 2.9 feet cost a day. At 3 feet and above, scale the loss
// chances by the guide's safety factor.
short DoFord()
{
    int outcome = 0x3f8;
    CSupplyList* slist;
    short chanceoftrouble;
    int probability;

    slist = new CSupplyList;
    RiverModel::crossinganimation = fordOK;
    chanceoftrouble = CLandmark::landmark->GetRiverDepth();

    if (chanceoftrouble >= 25) {
        if (chanceoftrouble < 30) {
            delaydays = 1;
            outcome = 0x3fe;
        } else {
            // In deep water the three risks use different starting values.
            // Subtract 10 for oxen and 25 for people, then divide by safety.
            // The supplies test uses the full depth in tenths of a foot.
            probability = chanceoftrouble;
            probability -= 10;
            LoseOxen(static_cast<short>(probability / safetyfactor), slist);
            chanceoftrouble = CLandmark::landmark->GetRiverDepth();
            probability = chanceoftrouble;
            probability -= 25;
            probability /= safetyfactor;
            LosePeople(static_cast<short>(probability), slist);
            chanceoftrouble = CLandmark::landmark->GetRiverDepth();
            // Only a supply loss selects the sinking animation here. Losses of
            // oxen and travelers have already been recorded separately.
            if (LoseSupplies(static_cast<short>(chanceoftrouble / safetyfactor), slist) != 0) {
                RiverModel::crossinganimation = fordSink;
                outcome = 0x3ff;
            }
        }
    } else {
        int river_id = CLandmark::landmark->GetLandmarkID();
        switch (river_id) {
        // At the Big Blue the wagon can stick for a day in shallow water.
        case 2: {
            short chance = static_cast<short>(40 / safetyfactor);
            if (random(100) < chance) {
                outcome = 0x3f9;
                delaydays = 1;
                RiverModel::crossinganimation = fordStuck;
            } else {
                outcome = 0x3fa;
            }
            break;
        }
        // The Green and Snake share a tipping risk. A second roll decides
        // whether a tipped wagon also loses supplies.
        case 9:
        case 12: {
            outcome = 0x3fb;
            short chance = static_cast<short>(16 / safetyfactor);
            if (random(100) < chance) {
                outcome = 0x3fc;
                RiverModel::crossinganimation = fordTip;
                if (LoseSupplies(static_cast<short>(random(30) + 10), slist) != 0) {
                    outcome = 0x3fd;
                }
            }
            break;
        }
        }
    }

    delete slist;
    return static_cast<short>(outcome);
}

// A caulked wagon risks tipping in water at least 2.5 feet deep.
// Show the tip only if the crossing actually costs people or supplies.
short DoCaulk()
{
    int outcome = 0x408;
    short chance;
    short dif;
    CSupplyList* slist;
    short chanceoftrouble;
    int probability;

    dif = CLandmark::landmark->GetRiverDifficulty();
    chance = static_cast<short>((dif * 5) / safetyfactor);
    RiverModel::crossinganimation = floatOK;
    slist = new CSupplyList;

    chanceoftrouble = CLandmark::landmark->GetRiverDepth();
    if (chanceoftrouble >= 25 && random(100) < chance) {
        chanceoftrouble = CLandmark::landmark->GetRiverDepth();
        probability = ((chanceoftrouble * 2) - 60) /
            (safetyfactor * 3);
        LosePeople(static_cast<short>(probability), slist);

        dif = CLandmark::landmark->GetRiverDifficulty();
        probability = ((dif * 5) + 2) / safetyfactor;
        if (LoseSupplies(static_cast<short>(probability), slist) != 0) {
            RiverModel::crossinganimation = floatTip;
            outcome = 0x409;
        }
    }

    delete slist;
    return static_cast<short>(outcome);
}

// Difficulty sets the risk of a ferry accident at zero, five or ten
// percent. An accident with no losses gets its own message.
short DoFerry()
{
    unsigned int outcome = 1051;
    short chanceoftrouble, dif;
    CSupplyList* slist;

    RiverModel::crossinganimation = ferryOK;
    dif = CLandmark::landmark->GetRiverDifficulty();
    slist = new CSupplyList;

    if (dif < 5)
        chanceoftrouble = 0;
    else if (dif < 10)
        chanceoftrouble = 5;
    else
        chanceoftrouble = 10;

    if (random(100) < chanceoftrouble) {
        LosePeople(20, slist);
        LoseOxen(50, slist);

        if (LoseSupplies(80, slist) != 0) {
            RiverModel::crossinganimation = ferryBreak;
            outcome = 1052;
        } else {
            outcome = 1053;
        }
    }

    delete slist;
    return static_cast<short>(outcome);
}

// Resolve the chosen crossing, then save the result in second person
// for the dialog and first person for the journal. Return the days lost.
short __stdcall DoRiverCrossing(HWND hWnd)
{
    int method = crossingmethod;
    int response = 0;

    delaydays = 0;
    CurrentEvent::currentevent.eventnamestring = method + 0x385;

    switch (method) {
    case ford:
        response = DoFord();
        break;
    case caulk:
        response = DoCaulk();
        break;
    case ferry:
        response = DoFerry();
        break;
    }

    if (response != 0) {
        CUserMessage::usermessage.FillInMessage(response);
    }

    CurrentEvent::currentevent.summary = CUserMessage::usermessage.message2ndPerson;
    CurrentEvent::currentevent.logsummary = CUserMessage::usermessage.message1stPerson;
    return delaydays;
}
