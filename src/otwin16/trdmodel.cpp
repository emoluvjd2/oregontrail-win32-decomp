// Work out which supplies can change hands in a trade.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"

// The value of an offer depends on the current stop.
// Trades start with the same prices as store purchases.

#include "usergame.h"
#include "usermsg.h"

#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"


// Portraits in the supplemental resource module. Their IDs have gaps.
// Sorting by resource ID would change which portrait a given roll picks.
const int traderjim = 16181;
const int miles = 16182;
const int biglouie = 16184;
const int rebecca = 16185;
const int marnie = 16191;
const int celinda = 16193;
const int sioux = 16195;
const int jacob = 16201;
const int alonzo = 16194;

// The request and counteroffer survive across the two trade dialogs.
// userwant is the item the party will receive. traderwant is the item
// that must leave the wagon. Both quantities are in inventory units.

static short userwant;
static short userqty;
static short traderwant;
static short traderqty;
static int dealdone = 0;

static signed char ItemAndQty[40];
static signed char exchangename[40];

// The message formatter keeps pointers to both strings until the
// dialog accepts or refuses the trade. An accepted offer reuses them
// for the journal entry.
enum {
    supplyName = 900,
    tradeOffer = 1100,
    noTrade = 1101,
    noRoom = 1102,
    tooManyOxen = 1103,
    tradeAccepted = 1104
};

// Find a counteroffer for the requested item and quantity.
// The trader asks for 100 to 219 percent of the local cost.
// Sample the other seven items without replacement. Drawing an
// unavailable item again consumes a random number but no try.

int pascal SetupTrade(short item, short qty)
{
    CSupplyList slist;
    unsigned int strid;
    long CostInCents;
    signed char itemname[40];
    dealdone = 0;
    int available[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    int foundatrade = 0;
    short tries = 1;
    long ExchangeRate = random(120) + 100;

    traderwant = userwant = item;
    userqty = qty;

    // Each item has adjacent singular and plural names.
    LoadString(Main::hInstance, item * 2 + (qty > 1) + supplyName, itemname, 39);
    wsprintf(ItemAndQty, "%d %s", qty, itemname);
    usermessage.SetSupply(ItemAndQty);

    // Half the requests fail before the wagon capacity test.
    if (random(2)) {
        usermessage.FillInMessage(noTrade);
        return 0;
    }

    // The ox team has its own refusal message.
    if (slist.CantCarry(item, qty)) {
        if (item == ox)
            strid = tooManyOxen;
        else
            strid = noRoom;
        usermessage.FillInMessage(strid);
        return 0;
    }
    available[item] = 0;

    // Keep the fractional dollar until the final division.
    CostInCents = landmark->GetCost(item, qty) * ExchangeRate / 100;

    while (!foundatrade && tries < 8) {
        traderwant = random(8);
        if (available[traderwant]) {
            ++tries;
            available[traderwant] = 0;

            traderqty = CostInCents / landmark->GetCost(traderwant, 1);
            if (traderqty > 0) {
                // The party must keep at least one ox.
                switch (traderwant) {
                case ox:
                    if (usergame->GetOxen() > traderqty)
                        foundatrade = 1;
                    break;
                case clothes:
                    if (usergame->GetClothing() >= traderqty)
                        foundatrade = 1;
                    break;
                case bullet:
                    if (usergame->GetBullets() >= traderqty)
                        foundatrade = 1;
                    break;
                case wheel:
                    if (usergame->GetWheels() >= traderqty)
                        foundatrade = 1;
                    break;
                case axle:
                    if (usergame->GetAxles() >= traderqty)
                        foundatrade = 1;
                    break;
                case tongue:
                    if (usergame->GetTongues() >= traderqty)
                        foundatrade = 1;
                    break;
                case food:
                    if (usergame->GetTotalFood() >= traderqty)
                        foundatrade = 1;
                    break;
                case dollar:
                    if (usergame->GetMoney() >= traderqty * 100L)
                        foundatrade = 1;
                    break;
                }
            }
        }
    }
    if (!foundatrade) {
        usermessage.FillInMessage(noTrade);
    } else {
        LoadString(Main::hInstance, traderwant * 2 + (traderqty > 1) + supplyName, itemname, 39);
        wsprintf(exchangename, "%d %s", traderqty, itemname);
        usermessage.SetEntity(exchangename);
        usermessage.FillInMessage(tradeOffer);
    }
    return foundatrade;
}

// Trader portrait
//
// TradeDudeDlgProc loads the speech balloon and the figure while
// handling WM_INITDIALOG. It passes this ID to LoadDIB for the
// picture in that figure.
//
// SetupTrade has already decided what the trader will say. The
// portrait is independent of that decision. The dialog still asks
// for one when no deal is possible.
//
// A single draw indexes the nine entries. Keeping the table local
// reproduces the copy into the stack frame recorded as people.
// The supply slot called people belongs to a different scope.

unsigned int pascal GetTraderBMP()
{
    unsigned int people[9] = {traderjim, miles, biglouie, rebecca, marnie,
                              celinda, sioux, jacob, alonzo};

    return people[random(9)];
}

// The player sees the second-person text when the trader dialog
// opens. This includes the refusal messages. A successful request
// still needs the player's approval before anything changes hands.
//
// DoTrade prepares a fresh message for the completed exchange.
// Its first-person version is suitable for the journal.
//
// The dialog also has a result word named tradeDone. That word
// controls which buttons are visible and tells the travel window
// whether the player accepted. The file variable dealdone only
// selects the voice returned here.
//
// TravelClass::DoTrade reads the first-person buffer directly.
// This getter only returns a pointer to an existing buffer.

signed char *pascal GetTraderText()
{
    if (dealdone)
        return usermessage.GetFinishedMessage(firstperson);
    return usermessage.GetFinishedMessage(secondperson);
}

// Apply an accepted exchange
//
// The two lists start empty. Each carries exactly one side of
// the deal. SetupTrade already checked carrying capacity and
// counted the supplies available for payment.
//
// Credit the requested goods first. The other list then pays
// the trader. Both methods convert whole dollars into cents
// when updating the party's cash balance.
//
// Apply both halves before announcing that the deal is complete.
// The temporary lists are only needed while updating the wagon.
// The accepted offer remains recorded in dealdone.
void pascal DoTrade()
{
    CSupplyList *ulist = new CSupplyList;
    CSupplyList *tlist = new CSupplyList;

    // ulist holds the party's request.
    ulist->sl[userwant] = userqty;
    ulist->AddToWagon();

    // tlist holds the trader's price.
    tlist->sl[traderwant] = traderqty;
    tlist->TakeFromWagon();

    usermessage.FillInMessage(tradeAccepted);

    delete ulist;
    delete tlist;
    dealdone = 1;
}
