// LANDMARK.CPP (Win16 5:0000).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/main.h"
#include <string.h>
#include "landmark.h"
#include "../constant.h"
#include "usergame.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"

CLandmark* CLandmark::landmark = 0;

enum { september = 8, november = 10, firstperson = 1 };

// LANDMARK.CPP, lines 36-56. Each release uses its own record layout.
const int lmoffset = 1200, kLandmarkResource = 500;

// Copy one complete landmark record out of the support DLL before releasing the resource.
void CLandmark::InitData(short lmid)
{
    HGLOBAL hLandmark;
    HRSRC lmres;
    CLandmark *lpLandmark;
    DWORD rsize;

    lmres = FindResource(Main::hSuppInst, MAKEINTRESOURCE(lmoffset + lmid),
                         MAKEINTRESOURCE(kLandmarkResource));
    rsize = sizeof(CLandmark);
    hLandmark = LoadResource(Main::hSuppInst, lmres);
    lpLandmark = (CLandmark *)LockResource(hLandmark);
    memcpy(CLandmark::landmark, lpLandmark, rsize);
    FreeResource(hLandmark);
}

// Lines 71-83. Snow takes precedence over the autumn scene.
unsigned int CLandmark::GetSceneID()
{
    unsigned int i = 0;
    if (CUserGame::usergame->GetAccumsnow() != 0)
        i = 2;
    else if (CUserGame::usergame->SimTime.GetMonth() >= september &&
             CUserGame::usergame->SimTime.GetMonth() <= november)
        i = 4;
    if (CUserGame::usergame->GetWeather() > 0)
        ++i;
    return scenebmps[i];
}

// Lines 99-129. The Borland public spells this JounalEntry.
char *CLandmark::JounalEntry()
{
    CSupplyList slist;
    char tempstr[50];

    LoadString(Main::hSuppInst, GetName(), tempstr, 40);
    CUserMessage::usermessage.SetEntity(tempstr);
    switch (landmarkID) {
    case kansas_river:
    case big_blue_river:
    case south_pass:
    case green_river:
    case snake_river:
    case grande_ronde:
        CUserMessage::usermessage.FillInMessage(0x47f);
        break;

    case fort_kearney:
    case chimney_rock:
    case fort_laramie:
    case independence_rock:
    case fort_bridger:
    case soda_springs:
    case fort_hall:
    case fort_boise:
    case fort_walla_walla:
    case dalles:
        CUserMessage::usermessage.FillInMessage(0x480);
        break;
    }
    return CUserMessage::usermessage.GetFinishedMessage(firstperson);
}
