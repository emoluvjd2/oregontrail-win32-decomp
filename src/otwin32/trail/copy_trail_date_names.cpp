#include <string.h>
// USERGAME.CPP. Calendar, supply prices in cents and saved journey identifiers.

#include "usergame.h"
#include "../constant.h"
#include "landmark.h"
#include <stddef.h>

typedef char SavedJourneyWeatherOffsetCheck[
    offsetof(CUserGame, Weather) == 0x50 ? 1 : -1];
typedef char SavedJourneyLogTimeOffsetCheck[
    offsetof(CUserGame, LogTime) == 0x13e ? 1 : -1];
typedef char SavedJourneyRainOffsetCheck[
    offsetof(CUserGame, Accumrain) == 0x54 ? 1 : -1];
typedef char SavedJourneySnowOffsetCheck[
    offsetof(CUserGame, Accumsnow) == 0x56 ? 1 : -1];
typedef char SavedJourneyWagonConditionOffsetCheck[
    offsetof(CUserGame, WagonCondition) == 0x5a ? 1 : -1];
typedef char SavedJourneyMileageOffsetCheck[
    offsetof(CUserGame, TotalMiles) == 0x5c ? 1 : -1];
typedef char SavedJourneyLastHuntOffsetCheck[
    offsetof(CUserGame, LastHunt) == 0x8c ? 1 : -1];
typedef char SavedJourneyRouteOffsetCheck[
    offsetof(CUserGame, NextLandmark) == 0x8e ? 1 : -1];
typedef char SavedJourneyRationOffsetCheck[
    offsetof(CUserGame, Rations) == 0x90 ? 1 : -1];
typedef char SavedJourneyRouteCountOffsetCheck[
    offsetof(CUserGame, TotalLandmarks) == 0x5e ? 1 : -1];
typedef char SavedJourneyHistoryOffsetCheck[
    offsetof(CUserGame, Visited) == 0x60 ? 1 : -1];
typedef char SavedJourneyNameOffsetCheck[
    offsetof(CUserGame, name) == 0xc0 ? 1 : -1];
typedef char SavedJourneyPaceOffsetCheck[
    offsetof(CUserGame, Pace) == 0x92 ? 1 : -1];
typedef char SavedJourneyClothingOffsetCheck[
    offsetof(CUserGame, Clothing) == 0x9a ? 1 : -1];
typedef char SavedJourneyAmmunitionOffsetCheck[
    offsetof(CUserGame, Bullets) == 0x9c ? 1 : -1];
typedef char SavedJourneyWheelsOffsetCheck[
    offsetof(CUserGame, Wheels) == 0x9e ? 1 : -1];
typedef char SavedJourneyAxlesOffsetCheck[
    offsetof(CUserGame, Axles) == 0xa0 ? 1 : -1];
typedef char SavedJourneyTonguesOffsetCheck[
    offsetof(CUserGame, Tongues) == 0xa2 ? 1 : -1];
typedef char SavedJourneyPreservedFoodOffsetCheck[
    offsetof(CUserGame, Food) == 0xa4 ? 1 : -1];
typedef char SavedJourneyPerishableFoodOffsetCheck[
    offsetof(CUserGame, PerishableFood) == 0xa6 ? 1 : -1];
typedef char SavedJourneyCashOffsetCheck[
    offsetof(CUserGame, Money) == 0xa8 ? 1 : -1];
typedef char SavedJourneyPartyOffsetCheck[
    offsetof(CUserGame, healthcondition) == 0x116 ? 1 : -1];
typedef char SavedJourneyMonthOffsetCheck[
    offsetof(CUserGame, SimTime) + offsetof(CSimTime, month) == 0x13a ? 1 : -1];
typedef char SavedJourneySizeCheck[sizeof(CUserGame) == 0x158 ? 1 : -1];

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma intrinsic(strcpy)
#pragma intrinsic(strcmp)

short monthdays[12] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

long CLandmark::basecosts[8] = {
    oxcost, clothescost, bulletcost, wheelcost, axlecost, tonguecost, foodcost, dollarcost
};

static char GameFormatVersion[] = "1.0";
static char Company[] = "MECC";
static char GameName[] = OT_TEXT_PRODUCT_TITLE;
CUserGame* CUserGame::usergame = 0;

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "calendar_day.inl"

#include "game_signature.inl"

#pragma optimize("", on)
