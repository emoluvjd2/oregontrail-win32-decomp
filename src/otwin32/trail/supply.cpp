// USERMSG.CPP. Supplies, wagon capacity and losses.
#include "../trade/trade_adjustment_list.h"
#include "usergame.h"

// Slot names and limits from the Borland USERMSG and USERGAME records.
#include "../trade/supplies.h"
const int people = 8, peoplemax = 5;
const long dollarcost = 100;

#pragma optimize("s", off)
#pragma optimize("t", on)

CSupplyList::CSupplyList()
{
    short i;
    for (i = 0; i < people + peoplemax; ++i)
        sl[i] = 0;
}

void CSupplyList::AddToWagon()
{
    short maxnew;

    // Leave the list holding the quantities accepted by the wagon.
    maxnew = (short)(oxenmax - CUserGame::usergame->GetOxen());
    if (sl[ox] > maxnew) {
        sl[ox] = maxnew;
    }
    maxnew = (short)(clothesmax - CUserGame::usergame->GetClothing());
    if (sl[clothes] > maxnew) {
        sl[clothes] = maxnew;
    }
    maxnew = (short)(bulletsmax - CUserGame::usergame->GetBullets());
    if (sl[bullet] > maxnew) {
        sl[bullet] = maxnew;
    }
    maxnew = (short)(wheelmax - CUserGame::usergame->GetWheels());
    if (sl[wheel] > maxnew) {
        sl[wheel] = maxnew;
    }
    maxnew = (short)(axlemax - CUserGame::usergame->GetAxles());
    if (sl[axle] > maxnew) {
        sl[axle] = maxnew;
    }
    maxnew = (short)(tonguemax - CUserGame::usergame->GetTongues());
    if (sl[tongue] > maxnew) {
        sl[tongue] = maxnew;
    }
    maxnew = (short)(foodmax - CUserGame::usergame->GetTotalFood());
    if (sl[food] > maxnew) {
        sl[food] = maxnew;
    }

    CUserGame::usergame->SetOxen(CUserGame::usergame->GetOxen() + sl[ox]);
    CUserGame::usergame->SetClothing(CUserGame::usergame->GetClothing() + sl[clothes]);
    CUserGame::usergame->SetBullets(CUserGame::usergame->GetBullets() + sl[bullet]);
    CUserGame::usergame->SetWheels(CUserGame::usergame->GetWheels() + sl[wheel]);
    CUserGame::usergame->SetAxles(CUserGame::usergame->GetAxles() + sl[axle]);
    CUserGame::usergame->SetTongues(CUserGame::usergame->GetTongues() + sl[tongue]);
    CUserGame::usergame->SetFood(CUserGame::usergame->GetFood() + sl[food]);

    // Entries are whole dollars. The saved balance is in cents.
    CUserGame::usergame->SetMoney(CUserGame::usergame->GetMoney() + sl[dollar] * long(dollarcost));
}

#include "supply_present.inl"

// USERMSG.CPP, lines 224-257. Cash has no carrying limit.
int CSupplyList::CantCarry(short item, short qty)
{
    switch (item) {
    case ox:
        if (qty + CUserGame::usergame->GetOxen() > oxenmax)
            return 1;
        break;
    case clothes:
        if (qty + CUserGame::usergame->GetClothing() > clothesmax)
            return 1;
        break;
    case bullet:
        if (qty + CUserGame::usergame->GetBullets() > bulletsmax)
            return 1;
        break;
    case wheel:
        if (qty + CUserGame::usergame->GetWheels() > wheelmax)
            return 1;
        break;
    case axle:
        if (qty + CUserGame::usergame->GetAxles() > axlemax)
            return 1;
        break;
    case tongue:
        if (qty + CUserGame::usergame->GetTongues() > tonguemax)
            return 1;
        break;
    case food:
        if (qty + CUserGame::usergame->GetTotalFood() > foodmax)
            return 1;
        break;
    }
    return 0;
}

// USERGAME.CPP. The daily ration depends on the number still living.
short CUserGame::PeopleCount()
{
    short living = 0;
    short i = 0;
    do {
        if (healthcondition[i] != kDead) {
            ++living;
        }
        ++i;
    } while (i < peoplemax);

    return living;
}

// Use perishable food before regular stores. At ten pounds a day or
// more, set aside one pound of regular food for the meal if available.
void CUserGame::UpdateFood()
{
    short totaleats = (short)(PeopleCount() * (3 - GetRations()));

    if (totaleats >= 10 && Food > 0) {
        Food = (short)(Food - 1);
        PerishableFood = (short)(PerishableFood + (1 - totaleats));
    } else {
        PerishableFood = (short)(PerishableFood - totaleats);
    }

    if (PerishableFood < 0) {
        Food = (short)(Food + PerishableFood);
        PerishableFood = 0;

        if (Food < 0) {
            Food = 0;
        }
    }
}

#pragma optimize("", on)
