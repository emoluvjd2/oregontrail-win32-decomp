#include "usergame.h"
// USERGAME.CPP. Wagon weight in pounds, including the empty wagon.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

enum {
    EmptyWagon = 500,
    ClothesWeight = 3,
    RoundsPerBox = 20,
    BoxWeight = 2,
    WheelWeight = 40,
    AxleWeight = 70,
    TongueWeight = 50
};

// Drop Supplies counts a partial box. Only complete boxes add weight here.
static inline short FullBoxes(short rounds)
{
    return rounds / RoundsPerBox;
}

#pragma optimize("s", off)
#pragma optimize("t", on)

// Both kinds of food are already in pounds. Each spare part adds its own weight.
short CUserGame::GetWagonWeight() const
{
    const int boxes = FullBoxes(GetBullets());
    return static_cast<short>(
        EmptyWagon + GetClothing() * ClothesWeight + boxes * BoxWeight +
        GetWheels() * WheelWeight +
        GetAxles() * AxleWeight +
        GetTongues() * TongueWeight +
        GetFood() + GetPerishableFood());
}

// Load labels are Light, Middling, Heavy and Overloaded.
unsigned int CUserGame::GetWagonWeightStr() const
{
    int strid = 0x90;
    short w = GetWagonWeight();

    if (w > 1000) {
        strid = 0x91;
    }

    if (w > 2000) {
        ++strid;
    }

    if (w > 3000) {
        ++strid;
    }

    return strid;
}

#pragma optimize("", on)
