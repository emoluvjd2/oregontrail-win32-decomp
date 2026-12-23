// Work out the price of a trade and update the inventory if accepted.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "trdmodel.h"
#include "../app/main.h"
#include "../app/random.h"
#include "../trail/usermsg.h"
#include "trade_adjustment_list.h"
#include "../trail/usergame.h"
#include "store_prices.h"
#include "supplies.h"

// TRDMODEL.CPP, lines 174-180. Portrait names from the Win16 debug records.
const int traderjim = 16181, miles = 16182, biglouie = 16184;
const int rebecca = 16185, marnie = 16191, celinda = 16193;
const int sioux = 16195, jacob = 16201, alonzo = 16194;

const int firstperson = 1, secondperson = 0;

// The message formatter holds pointers to the two item descriptions.
// They stay valid until the player accepts or refuses the exchange.
#define supplyName 900
#define tradeOffer 1100
#define noTrade 1101
#define noRoom 1102
#define tooManyOxen 1103
#define tradeAccepted 1104

// The party receives userqty of userwant in exchange for traderqty of traderwant.
static int dealdone = 0;
static short userwant, userqty, traderwant, traderqty;
static char exchangename[40];
static char ItemAndQty[40];

// Ask for 100 to 219 percent of the local cost. Sample the other
// seven items without replacement. A repeated draw uses a random
// number but does not count as another offer.
int __stdcall SetupTrade(short item, short qty)
{
    CSupplyList slist;
    char itemname[40];
    dealdone = 0;
    // Count the requested item as tried so it cannot become the counter-offer.
    short tries = 1;
    int available[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    int foundatrade = 0;
    long ExchangeRate = random(120) + 100;
    traderwant = userwant = item;
    userqty = qty;

    LoadStringA(Main::hInstance, item * 2 + (qty > 1 ? 1 : 0) + supplyName, itemname, 39);
    wsprintfA(ItemAndQty, "%d %s", qty, itemname);
    CUserMessage::usermessage.SetSupply(ItemAndQty);

    if (random(2)) {
        CUserMessage::usermessage.FillInMessage(noTrade);
        return 0;
    }
    if (slist.CantCarry(item, qty)) {
        unsigned int strid = item == ox ? tooManyOxen : noRoom;
        CUserMessage::usermessage.FillInMessage(strid);
        return 0;
    }

    available[item] = 0;
    long CostInCents =
        CLandmark::landmark->GetCost(item, qty) * ExchangeRate / 100;
    while (!foundatrade && tries < 8) {
        traderwant = static_cast<short>(random(8));
        if (available[traderwant]) {
            ++tries;
            available[traderwant] = 0;
            traderqty = static_cast<short>(
                CostInCents / CLandmark::landmark->GetCost(traderwant, 1));
            if (traderqty > 0) {
                switch (traderwant) {
                case ox:
                    if (CUserGame::usergame->GetOxen() > traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case clothes:
                    if (CUserGame::usergame->GetClothing() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case bullet:
                    if (CUserGame::usergame->GetBullets() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case wheel:
                    if (CUserGame::usergame->GetWheels() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case axle:
                    if (CUserGame::usergame->GetAxles() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case tongue:
                    if (CUserGame::usergame->GetTongues() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case food:
                    if (CUserGame::usergame->GetTotalFood() >= traderqty) {
                        foundatrade = 1;
                    }
                    break;
                case dollar:
                    if (CUserGame::usergame->GetMoney() >= traderqty * 100) {
                        foundatrade = 1;
                    }
                    break;
                }
            }
        }
    }

    if (!foundatrade) {
        CUserMessage::usermessage.FillInMessage(noTrade);
    } else {
        LoadStringA(Main::hInstance,
            supplyName + traderwant * 2 +
                (traderqty > 1 ? 1 : 0),
            itemname, 39);
        wsprintfA(exchangename, "%d %s", traderqty, itemname);
        CUserMessage::usermessage.SetEntity(exchangename);
        CUserMessage::usermessage.FillInMessage(tradeOffer);
    }
    return foundatrade;
}

// Select one of nine portraits for this visit.
unsigned int __stdcall GetTraderBMP()
{
    unsigned int people[9] = {traderjim, miles, biglouie, rebecca, marnie,
                              celinda, sioux, jacob, alonzo};
    return people[random(9)];
}

// Use second person in the dialog and first person in the journal.
char* __stdcall GetTraderText()
{
    if (dealdone) {
        return CUserMessage::usermessage.GetFinishedMessage(firstperson);
    }

    return CUserMessage::usermessage.GetFinishedMessage(secondperson);
}

// Apply an accepted bargain in order. Load what the party receives
// before removing what the trader requested.
void __stdcall DoTrade()
{
    CSupplyList* ulist = new CSupplyList;
    CSupplyList* tlist = new CSupplyList;

    ulist->sl[userwant] = userqty;
    ulist->AddToWagon();

    tlist->sl[traderwant] = traderqty;
    tlist->TakeFromWagon();

    CUserMessage::usermessage.FillInMessage(tradeAccepted);

    delete ulist;
    delete tlist;

    dealdone = 1;
}
