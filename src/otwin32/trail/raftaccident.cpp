// RNDEVENT.CPP, lines 115-159. Losses after hitting a rock.
#include <windows.h>
#include "../app/random.h"
#include "../app/main.h"
#include "trail_event_dialog_runtime.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"
#include "usergame.h"

#pragma comment(lib, "user32.lib")

enum { ox, clothes, bullet, wheel, axle, tongue, food, dollar, people };
const int peoplemax = 5, secondperson = 0;

#pragma optimize("s", off)
#pragma optimize("t", on)

char *raftaccident()
{
    short i;
    char drowned[12];
    CSupplyList *slist = new CSupplyList;

    for (i = 0; i < CUserGame::usergame->GetOxen(); ++i) {
        if (random(100) < 40)
            ++slist->sl[ox];
    }
    slist->sl[wheel] = random(CUserGame::usergame->GetWheels() + 1);
    slist->sl[food] = random(CUserGame::usergame->GetTotalFood() + 1);
    slist->sl[axle] = random(CUserGame::usergame->GetAxles() + 1);
    slist->sl[tongue] = random(CUserGame::usergame->GetTongues() + 1);
    slist->sl[bullet] = random(CUserGame::usergame->GetBullets() + 1);
    slist->sl[clothes] = random(CUserGame::usergame->GetClothing() + 1);

    // The leader is at risk only when traveling alone.
    if (CUserGame::usergame->PeopleCount() == 1) {
        if (random(100) < 40)
            slist->sl[people] = 1;
    } else {
        for (i = 1; i < peoplemax; ++i) {
            if (random(100) < 40)
                slist->sl[people + i] = 1;
        }
    }

    slist->TakeFromWagon();
    if (slist->SomethingThere()) {
        // The original asks the support DLL for a label stored in the EXE.
        LoadString(Main::hSuppInst, 943, drowned, 11);
        CurrentEvent::currentevent.extralines = slist->FillInSupplies(drowned);
        CUserMessage::usermessage.FillInMessage(940);
    } else
        CUserMessage::usermessage.FillInMessage(941);

    delete slist;
    return CUserMessage::usermessage.GetFinishedMessage(secondperson);
}

#pragma optimize("", on)
