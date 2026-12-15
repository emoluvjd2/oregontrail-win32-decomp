// GRAVES.CPP
#include <windows.h>
#include "usergame.h"
#include <string.h>
#include "../app/main.h"
#include "landmark.h"
#include "graves.h"

CGrave* CGrave::grave = 0;

#pragma intrinsic(strcpy)
#pragma optimize("s", off)
#pragma optimize("t", on)

static inline short GetLastLandmark(const CUserGame& game)
{
    short last = 0;
    short count;
    if ((count = game.GetTotalLandmarks()) != 0)
        last = game.Visited[count - 1];
    return last;
}

CGrave::CGrave()
    : zone(-1)
{
}

// Write the default on first use. Only an explicit 'off' disables gravesites.
int CGrave::GraveSetting()
{
    char grsetting[6];
    int settingexists;
    char section[] = "Game Configuration";
    char var[] = "GraveSites";

    settingexists = GetPrivateProfileStringA(section, var, "", grsetting,
                                             sizeof grsetting, Main::iniFileName);
    if (!settingexists) {
        strcpy(grsetting, "on");
        WritePrivateProfileStringA(section, var, grsetting, Main::iniFileName);
    }
    return lstrcmpiA(grsetting, "off") != 0;
}

// Keep the grave and its seen flag until the party enters a different zone.
void CGrave::LoadGrave()
{
    char section[10];
    short z = CLandmark::landmark->GetZone();

    if (zone == z)
        return;
    zone = z;
    wsprintfA(section, "Zone %d", z);
    lastlandmark = GetPrivateProfileIntA(section, "GraveLastLandmark", -1, Main::iniFileName);
    nextlandmark = GetPrivateProfileIntA(section, "GraveNextLandmark", -1, Main::iniFileName);
    milestonext = GetPrivateProfileIntA(section, "GraveMilesToNext", -1, Main::iniFileName);
    GetPrivateProfileStringA(section, "GraveName", "", name, sizeof name, Main::iniFileName);
    GetPrivateProfileStringA(section, "Epitaph", "", epitaph, sizeof epitaph, Main::iniFileName);
    seen = 0;
}

// Each zone stores one grave. The two landmarks and miles remaining locate it on the trail.
void CGrave::SaveGrave(const char* p_epitaph)
{
    char buf[10], section[10];

    zone = CLandmark::landmark->GetZone();
    lastlandmark = GetLastLandmark(*CUserGame::usergame);
    nextlandmark = CUserGame::usergame->GetNextLandmark();
    milestonext = CUserGame::usergame->MilesToNextLandmark();
    strcpy(name, CUserGame::usergame->GetName(0));
    strncpy(epitaph, p_epitaph, sizeof epitaph);

    wsprintfA(section, "Zone %d", zone);
    wsprintfA(buf, "%d", lastlandmark);
    WritePrivateProfileStringA(section, "GraveLastLandmark", buf, Main::iniFileName);
    wsprintfA(buf, "%d", nextlandmark);
    WritePrivateProfileStringA(section, "GraveNextLandmark", buf, Main::iniFileName);
    wsprintfA(buf, "%d", milestonext);
    WritePrivateProfileStringA(section, "GraveMilesToNext", buf, Main::iniFileName);
    WritePrivateProfileStringA(section, "GraveName", name, Main::iniFileName);
    WritePrivateProfileStringA(section, "Epitaph", epitaph, Main::iniFileName);
}

// A grave is reported only on the day the party reaches its mile marker.
int CGrave::GraveToday()
{
    if (!GraveSetting() || seen == 1)
        return 0;

    if (lastlandmark == GetLastLandmark(*CUserGame::usergame) &&
        nextlandmark == CUserGame::usergame->GetNextLandmark() &&
        milestonext <= CUserGame::usergame->MilesToNextLandmark() &&
        CUserGame::usergame->MilesToNextLandmark() - CUserGame::usergame->GetMilesToday() < milestonext)
        return 1;
    return 0;
}

#pragma optimize("", on)
