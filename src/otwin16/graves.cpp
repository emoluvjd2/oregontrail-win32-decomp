// Save the inscription and position of a grave along the trail.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"

// A grave belongs to a stretch of trail between landmarks.

#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"
// GRAVES.CPP. Persist the location and inscription of a grave.
// InitGameData creates one grave object for the whole journey.
// The epitaph dialog writes through this pointer. On a later trip,
// the daily update can find the marker and queue a grave event.
// CleanupGameData releases the object along with the other game data.

CGrave *grave = 0;

// The settings file keeps one marker per weather zone. Each section
// holds both the inscription and its position on the trail.
//
// The landmark record determines the zone. The two landmark IDs in
// the profile identify one branch of the route. The remaining miles
// measure the distance back from the next stop.
//
// LoadGrave reads the profile only when the zone changes. Starting
// at -1 forces the first lookup, even if the party starts in zone 0.
// That lookup also initializes the flag that prevents displaying a
// marker twice while the party remains in the same zone.

CGrave::CGrave()
{
    zone = -1;
}

// GraveToday reads the display option before checking the route.
// SaveGrave writes the inscription regardless of this setting.
//
//     [Game Configuration]
//     GraveSites=on
//
// A missing or empty setting enables grave markers. Write that
// default back so the next read can use it directly.
//
// GetPrivateProfileString returns the number of characters copied.
// Only a zero count triggers the write. Leave other values alone.
// The comparison ignores case. "off", "Off" and "OFF" all
// disable grave markers.

int CGrave::GraveSetting()
{
    signed char grsetting[6];  // Missing or empty values default to "on".
    int settingexists;
    signed char section[] = "Game Configuration";
    signed char var[] = "GraveSites";

    settingexists = GetPrivateProfileString(section, var, "", grsetting, sizeof grsetting, Main::iniFileName);
    if (!settingexists) {
        strcpy(grsetting, "on");
        WritePrivateProfileString(section, var, grsetting, Main::iniFileName);
    }
    if (!lstrcmpi(grsetting, "off"))
        return 0;
    return 1;
}

// The current landmark selects a profile section named "Zone N".
// A change of landmark within one zone keeps the same marker,
// including the flag that says the party has already seen it.
//
// GetZone reads the weather zone from the loaded landmark record.
// LoadGrave and SaveGrave use that same zone number.


// Load the grave only when the party enters a different zone.
// Missing location fields default to -1. The two landmark IDs
// and the mileage must describe the party's route for GraveToday
// to report a match. The name and epitaph default to empty strings.
//
// CGraveSite sets seen when it displays the inscription.
void CGrave::LoadGrave()
{
    char section[10];

    int z = landmark->GetZone();
    if (zone != z) {
        zone = z;
        wsprintf(section, "Zone %d", z);
        lastlandmark = GetPrivateProfileInt(section, "GraveLastLandmark", -1, Main::iniFileName);
        nextlandmark = GetPrivateProfileInt(section, "GraveNextLandmark", -1, Main::iniFileName);
        milestonext = GetPrivateProfileInt(section, "GraveMilesToNext", -1, Main::iniFileName);
        GetPrivateProfileString(section, "GraveName", "", name, sizeof name, Main::iniFileName);
        GetPrivateProfileString(section, "Epitaph", "", epitaph, sizeof epitaph, Main::iniFileName);
        seen = 0;
    }
}

// The profile stores the text and three location fields under the
// same zone key. The next run reads these back in LoadGrave.
//
// Each zone has a single marker. Saving another party in that zone
// replaces both the location and the inscription, even if the two
// parties took different branches of the trail.
//
// The two landmark IDs identify a stretch of road. Measuring from
// the next landmark keeps the location independent of the distance
// either party traveled before reaching that road.
//
// The death dialog limits the inscription to maxepitaph - 1 characters
// and replaces line breaks with spaces before calling SaveGrave.
void CGrave::SaveGrave(signed char *p_epitaph)
{
    char section[10];
    char buf[10];

    zone = landmark->GetZone();
    lastlandmark = usergame->GetLastLandmark();
    nextlandmark = usergame->GetNextLandmark();
    milestonext = usergame->MilesToNextLandmark();
    strcpy(name, (signed char *)usergame->GetName(0));
    strncpy(epitaph, p_epitaph, sizeof epitaph);

    wsprintf(section, "Zone %d", zone);

    wsprintf(buf, "%d", lastlandmark);
    WritePrivateProfileString(section, "GraveLastLandmark", buf, Main::iniFileName);

    wsprintf(buf, "%d", nextlandmark);
    WritePrivateProfileString(section, "GraveNextLandmark", buf, Main::iniFileName);

    wsprintf(buf, "%d", milestonext);
    WritePrivateProfileString(section, "GraveMilesToNext", buf, Main::iniFileName);

    WritePrivateProfileString(section, "GraveName", (char *)name, Main::iniFileName);
    WritePrivateProfileString(section, "Epitaph", (char *)epitaph, Main::iniFileName);
}

// CUserGame::ANewDay checks for a grave before processing the day's
// events. On a travel day UpdateMiles has already credited the previous
// journey and calculated how far the party can travel today.
//
// Both endpoints must match. The remaining mileage then counts down
// toward the next landmark, so the starting distance is inclusive and
// the projected ending distance is exclusive.
//
// For example, a party starting 20 miles out and traveling 6 miles
// can see markers at 15 through 20 miles. A marker at 14 miles waits
// until the party moves again. A zero-mile day covers no markers.
//
// A match queues event 12. CGraveSite sets seen when it reports the
// inscription, and LoadGrave clears it when the zone changes.


int CGrave::GraveToday()
{
    if (!GraveSetting() || seen == 1)
        return 0;
    // Include the starting marker. A marker at today's endpoint must wait.
    if (lastlandmark == usergame->GetLastLandmark() &&
        nextlandmark == usergame->GetNextLandmark() &&
        milestonext <= usergame->MilesToNextLandmark() &&
        usergame->MilesToNextLandmark() - usergame->GetMilesToday() < milestonext)
        return 1;
    return 0;
}
