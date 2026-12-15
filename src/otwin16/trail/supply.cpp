#include "../gamevars.h"
#include "../oregon.h"
#include "../usermsg.h"
#ifdef OTWIN_GROUPED
#include "message_format.inl"

#include "messages.h"
#include "../msglist.inl"
#endif

// Every item count and every party slot starts at zero.
CSupplyList::CSupplyList()
{
    short i;
    for (i = 0; i < people + peoplemax; ++i)
        sl[i] = 0;
}

#ifdef OTWIN_GROUPED
// In the Win16 module the list formatter and test precede wagon changes.
#include "message_supplies.inl"
#include "supply_present.inl"
#endif

// Load the wagon
//
// Each kind of supply has its own capacity. Reduce the incoming
// quantity to the available space before updating any inventory.
// The list itself then holds the quantities accepted by the wagon.
//
// Trade checks the same limits in CantCarry before it offers a deal.
// There the player either gets the entire quantity or no offer.
//
// Food includes the perishable reserve when calculating free space.
// Newly acquired food goes into the ordinary stock.
//
// The cash entry has no upper limit here.
// The list holds whole dollars. Convert them to cents before
// adding them to the saved balance.
void CSupplyList::AddToWagon()
{
    short maxnew;
    maxnew = (short)(oxenmax - Game::usergame->GetOxen());
    if (sl[ox] > maxnew) {
        sl[ox] = maxnew;
    }
    maxnew = (short)(clothesmax - Game::usergame->GetClothing());
    if (sl[clothes] > maxnew) {
        sl[clothes] = maxnew;
    }
    maxnew = (short)(bulletsmax - Game::usergame->GetBullets());
    if (sl[bullet] > maxnew) {
        sl[bullet] = maxnew;
    }
    maxnew = (short)(wheelmax - Game::usergame->GetWheels());
    if (sl[wheel] > maxnew) {
        sl[wheel] = maxnew;
    }
    maxnew = (short)(axlemax - Game::usergame->GetAxles());
    if (sl[axle] > maxnew) {
        sl[axle] = maxnew;
    }
    maxnew = (short)(tonguemax - Game::usergame->GetTongues());
    if (sl[tongue] > maxnew) {
        sl[tongue] = maxnew;
    }
    maxnew = (short)(foodmax - Game::usergame->GetTotalFood());
    if (sl[food] > maxnew) {
        sl[food] = maxnew;
    }
    Game::usergame->SetOxen(Game::usergame->GetOxen() + sl[ox]);
    Game::usergame->SetClothing(Game::usergame->GetClothing() + sl[clothes]);
    Game::usergame->SetBullets(Game::usergame->GetBullets() + sl[bullet]);
    Game::usergame->SetWheels(Game::usergame->GetWheels() + sl[wheel]);
    Game::usergame->SetAxles(Game::usergame->GetAxles() + sl[axle]);
    Game::usergame->SetTongues(Game::usergame->GetTongues() + sl[tongue]);
    Game::usergame->SetFood(Game::usergame->GetFood() + sl[food]);
    Game::usergame->SetMoney(Game::usergame->GetMoney() + sl[dollar] * long(dollarcost));
}

#include "wagon_loss.inl"
#ifndef OTWIN_GROUPED
#include "supply_present.inl"
#endif
// Reject a trade that exceeds capacity. Cash has no carrying limit.
#pragma option -2
int CSupplyList::CantCarry(short item, short qty)
{
    switch (item) {
    case ox:
        if (qty + Game::usergame->GetOxen() > oxenmax)
            return 1;
        break;
    case clothes:
        if (qty + Game::usergame->GetClothing() > clothesmax)
            return 1;
        break;
    case bullet:
        if (qty + Game::usergame->GetBullets() > bulletsmax)
            return 1;
        break;
    case wheel:
        if (qty + Game::usergame->GetWheels() > wheelmax)
            return 1;
        break;
    case axle:
        if (qty + Game::usergame->GetAxles() > axlemax)
            return 1;
        break;
    case tongue:
        if (qty + Game::usergame->GetTongues() > tonguemax)
            return 1;
        break;
    case food:
        if (qty + Game::usergame->GetTotalFood() > foodmax)
            return 1;
        break;
    }
    return 0;
}

