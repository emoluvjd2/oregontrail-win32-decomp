#include <string.h>
// USERGAME.CPP. Calendar, supply prices in cents and saved journey identifiers.

#include "usergame.h"
#include "../constant.h"
#include "landmark.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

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

#include "calendar_day.inl"

#include "game_signature.inl"
