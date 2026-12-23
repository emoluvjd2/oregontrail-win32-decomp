// USERMSG.CPP. Check the supply list and load goods onto the wagon.
#include "../trade/trade_adjustment_list.h"
#include "usergame.h"
#include "../trade/supplies.h"

// The list records whole dollars. The party keeps its balance in cents.
const long dollarcost = 100;

// The list includes slots for goods and for individual party members.
int CSupplyList::SomethingThere()
{
    const int count = sizeof sl / sizeof sl[0];
    short i;
    int there = 0;
    for (i = 0; i < count; ++i) {
        there = sl[i] != 0 ? 1 : there;
    }
    return there;
}

// Limit each item to the space left and leave the accepted amounts in
// the list so that the event message describes what was actually loaded.
void CSupplyList::AddToWagon()
{
    short maxnew;

    maxnew = oxenmax - CUserGame::usergame->GetOxen();
    if (sl[ox] > maxnew) {
        sl[ox] = maxnew;
    }
    maxnew = clothesmax - CUserGame::usergame->GetClothing();
    if (sl[clothes] > maxnew) {
        sl[clothes] = maxnew;
    }
    maxnew = bulletsmax - CUserGame::usergame->GetBullets();
    if (sl[bullet] > maxnew) {
        sl[bullet] = maxnew;
    }
    maxnew = wheelmax - CUserGame::usergame->GetWheels();
    if (sl[wheel] > maxnew) {
        sl[wheel] = maxnew;
    }
    maxnew = axlemax - CUserGame::usergame->GetAxles();
    if (sl[axle] > maxnew) {
        sl[axle] = maxnew;
    }
    maxnew = tonguemax - CUserGame::usergame->GetTongues();
    if (sl[tongue] > maxnew) {
        sl[tongue] = maxnew;
    }
    maxnew = foodmax - CUserGame::usergame->GetTotalFood();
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
    CUserGame::usergame->SetMoney(CUserGame::usergame->GetMoney() + sl[dollar] * dollarcost);
}
