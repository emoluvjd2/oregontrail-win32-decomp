#ifndef OTWIN_STORE_PRICES_H
#define OTWIN_STORE_PRICES_H

#include "../trail/landmark.h"

// Prices are in cents. Cash keeps its face value when trading.
inline long CLandmark::GetCost(short item, short qty) const
{
    if (item == 7) {
        return qty * 100;
    }
    return (costmultiplier * basecosts[item] / 100) * qty;
}

#endif
