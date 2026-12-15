// USERMSG.CPP. Apply supply losses and report newly deceased travelers.
#include "../trade/trade_adjustment_list.h"
#include "usergame.h"

// Slot names and limits from the Borland USERMSG and USERGAME records.
#include "../trade/supplies.h"
const int people = 8, peoplemax = 5;
const short dead = CUserGame::kDead;

#pragma optimize("s", off)
#pragma optimize("t", on)

void CSupplyList::TakeFromWagon()
{
    // Limit each loss to what is still in the wagon.
    if (sl[ox] > CUserGame::usergame->GetOxen()) {
        sl[ox] = CUserGame::usergame->GetOxen();
    }
    if (sl[clothes] > CUserGame::usergame->GetClothing()) {
        sl[clothes] = CUserGame::usergame->GetClothing();
    }
    if (sl[bullet] > CUserGame::usergame->GetBullets()) {
        sl[bullet] = CUserGame::usergame->GetBullets();
    }
    if (sl[wheel] > CUserGame::usergame->GetWheels()) {
        sl[wheel] = CUserGame::usergame->GetWheels();
    }
    if (sl[axle] > CUserGame::usergame->GetAxles()) {
        sl[axle] = CUserGame::usergame->GetAxles();
    }
    if (sl[tongue] > CUserGame::usergame->GetTongues()) {
        sl[tongue] = CUserGame::usergame->GetTongues();
    }
    if (sl[food] > CUserGame::usergame->GetTotalFood()) {
        sl[food] = CUserGame::usergame->GetTotalFood();
    }

    CUserGame::usergame->SetOxen(CUserGame::usergame->GetOxen() - sl[ox]);
    CUserGame::usergame->SetClothing(CUserGame::usergame->GetClothing() - sl[clothes]);
    CUserGame::usergame->SetBullets(CUserGame::usergame->GetBullets() - sl[bullet]);
    CUserGame::usergame->SetWheels(CUserGame::usergame->GetWheels() - sl[wheel]);
    CUserGame::usergame->SetAxles(CUserGame::usergame->GetAxles() - sl[axle]);
    CUserGame::usergame->SetTongues(CUserGame::usergame->GetTongues() - sl[tongue]);

    // Consume perishable food first. Only the remainder comes from Food.
    if (CUserGame::usergame->GetPerishableFood() < sl[food]) {
        sl[food] -= CUserGame::usergame->GetPerishableFood();
        CUserGame::usergame->SetPerishableFood(0);
        CUserGame::usergame->SetFood(CUserGame::usergame->GetFood() - sl[food]);
    } else {
        CUserGame::usergame->SetPerishableFood(CUserGame::usergame->GetPerishableFood() - sl[food]);
    }

    short i;
    i = people;
    CUserGame::usergame->SetMoney(CUserGame::usergame->GetMoney() - 100L * sl[dollar]);

    // Clear earlier deaths from the report before recording the new ones.
    for (; i < people + peoplemax; ++i) {
        if (sl[i] != 0 && CUserGame::usergame->GetHealthCondition(i - people) == dead) {
            sl[i] = 0;
        }
    }
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i] != 0) {
            CUserGame::usergame->SetHealthCondition(i - people, dead);
        }
    }
}

#pragma optimize("", on)
