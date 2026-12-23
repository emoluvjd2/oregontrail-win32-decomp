#include "usergame.h"
#include "../constant.h"

// USERGAME.CPP. Wagon weight in pounds, including the empty wagon.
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

// Both kinds of food are already in pounds. Each spare part adds its own weight.
short CUserGame::GetWagonWeight() const
{
    const int boxes = FullBoxes(GetBullets());
    return EmptyWagon + GetClothing() * ClothesWeight + boxes * BoxWeight +
           GetWheels() * WheelWeight + GetAxles() * AxleWeight +
           GetTongues() * TongueWeight + GetFood() + GetPerishableFood();
}

// Four consecutive labels start with Light. A wagon right at a limit
// keeps the lighter description.
unsigned int CUserGame::GetWagonWeightStr() const
{
    const int lightWagon = 144;
    unsigned int strid = lightWagon;
    short weight = GetWagonWeight();

    if (weight > middling)
        ++strid;
    if (weight > heavy)
        ++strid;
    if (weight > overweight)
        ++strid;
    return strid;
}
