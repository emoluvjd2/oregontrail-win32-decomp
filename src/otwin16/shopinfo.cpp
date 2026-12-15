// LANDMARK.H. Local name, price multiplier and illustration used by STORE.CPP.
#include "landmark.h"
#include "trade/store_prices.h"
#include "oregon.h"
#include "usergame.h"

unsigned int CLandmark::GetName(short which) { return 0xd0 + cStringsPerGroup * which + landmarkname; }

// LANDMARK.H, lines 134-139. Only goods use the local price multiplier.
long CLandmark::GetCost(short item, short qty)
{
    if (item == dollar)
        return (long)qty * dollarcost;
    // Round the local price down to whole cents before multiplying.
    return qty * (StorePrices::basecosts[item] * costmultiplier / 100);
}

unsigned int CLandmark::GetStoreBmpID() { return storebmp; }
