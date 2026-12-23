// USERGAME.CPP. Calendar and saved game identification.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "../app/main.h"
#include "../constant.h"
#include "usergame.h"
#include "landmark.h"

// The two calendars share February's length. NextDay changes it at New Year.
short monthdays[12] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

// Each landmark applies its own markup to these starting prices in cents.
long CLandmark::basecosts[8] = {
    oxcost, clothescost, bulletcost, wheelcost, axlecost, tonguecost, foodcost, dollarcost
};

// GameOK checks these three fields before accepting a saved journey.
static char GameFormatVersion[] = "1.0";
static char Company[] = "MECC";
static char GameName[] = OT_TEXT_PRODUCT_TITLE;
CUserGame* CUserGame::usergame = 0;

// USERGAME.CPP, lines 61-73.
// January is month zero. At each new year, use the four-year leap cycle for February.
void CSimTime::NextDay()
{
    if (++day > monthdays[month]) {
        day = 1;
        if (++month > 11) {
            month = 0;
            if (++year % 4)
                monthdays[1] = 28;
            else
                monthdays[1] = 29;
        }
    }
    FormatDate();
}

// USERGAME.CPP, lines 89-99.
// The zero-based month doubles as the string resource ID for the month name.
void CSimTime::FormatDate()
{
    char dayText[4];
    char yearText[8];
    LoadString(Main::hInstance, month, (LPSTR)DateString, 15);
    strcat(DateString, " ");
    strcat(DateString, itoa(day, dayText, 10));
    strcat(DateString, ", ");
    strcat(DateString, itoa(year, yearText, 10));
}

// USERGAME.CPP, lines 115-121.
void CSimTime::InitMonth(short startMonth)
{
    month = startMonth;
    year = 1848;
    day = 1;
    FormatDate();
}

// USERGAME.CPP, lines 139-144.
CUserGame::CUserGame()
{
    strcpy(mecc, Company);
    strcpy(productname, GameName);
    strcpy(version, GameFormatVersion);
}

// USERGAME.CPP, lines 161-170.
// Company and title must match exactly. A version that sorts after this one is too new.
int CUserGame::GameOK()
{
    int wrongCompany = strcmp(mecc, Company);
    int wrongTitle = strcmp(productname, GameName);
    int tooNew = strcmp(version, GameFormatVersion) > 0;

    if (wrongCompany || wrongTitle || tooNew)
        return 0;
    return 1;
}
