#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"

// The current landmark supplies the prices and routes for this stop.

#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"
// Landmark resources in OREGONSP.DLL use type 500. The numeric ID
// is the route index plus 1200, starting with Independence at 1200.
enum { kLandmarkResource = 500 };

const int lmoffset = 1200;

CLandmark *landmark = 0;

// InitGameData allocates one CLandmark for the entire journey.
// InitData replaces its contents in place. The travel screen, store
// and hunting routines all read from this same object.
//
// The resource number identifies the stop. Its record includes the
// two possible exits, the distances to them and the weather zone.
// GetNextLandmark and GetDistance select the same branch.
//
// Copy just the record before releasing the resource. The loaded
// handle is temporary and the party may stay at a stop for days.
// The layout and field offsets are documented in LANDMARK.H.

void CLandmark::InitData(short lmid)
{
    HGLOBAL hLandmark;
    HRSRC lmres;
    CLandmark *lpLandmark;
    DWORD rsize;

    // The DLL stores each location in a full sector. Only the leading
    // 184 bytes hold the Win16 record, including the animal frequencies.
    lmres = FindResource(Main::hSuppInst,
                         MAKEINTRESOURCE(lmoffset + lmid),
                         MAKEINTRESOURCE(kLandmarkResource));
    rsize = sizeof(CLandmark);

    hLandmark = LoadResource(Main::hSuppInst, lmres);
    lpLandmark = (CLandmark *)LockResource(hLandmark);

    memcpy(landmark, lpLandmark, rsize);

    FreeResource(hLandmark);
}

// GetSceneID combines two sources of information. The landmark
// supplies the set of six bitmaps. The saved game supplies the
// date, weather and accumulated snow used to choose one of them.
//
// Each pair in scenebmps contains a fair-weather view followed by
// the view used when the weather code is positive.
//
//     0 and 1    Ordinary scenery
//     2 and 3    Snow on the ground
//     4 and 5    Autumn foliage
//
// Snow selects its own scene even in September through November.
// The weather code chooses a view only after the season is known.
unsigned int CLandmark::GetSceneID()
{
    unsigned int i = 0;
    // Snow takes precedence over the autumn scene.
    if (usergame->GetAccumsnow() != 0)
        i = 2;
    else if (usergame->SimTime.GetMonth() >= september &&
             usergame->SimTime.GetMonth() <= november)
        i = 4;
    if (usergame->GetWeather() > 0)
        ++i;
    return scenebmps[i];
}

// FillInMessage uses the current stop as the subject of the entry.
// GetName selects the first string in the group for this landmark.
// LoadString copies it into the local buffer passed to SetEntity.


// String 0x47f covers rivers and forks. Other stops use 0x480.
// Arrival messages use the first-person voice in the trail journal.
// Load the place name before formatting the journal entry. The first
// group of stops describes crossings and forks, the second describes
// other arrivals. The returned text occupies the first-person buffer
// of the current message. The caller must use it before the next event
// replaces that buffer.
//
// The Borland public spells this JounalEntry.
signed char *CLandmark::JounalEntry()
{
    CSupplyList slist;
    signed char tempstr[50];

    LoadString(Main::hSuppInst, GetName(), tempstr, 40);
    usermessage.SetEntity(tempstr);
    switch (landmarkID) {
    case kansas_river:
    case big_blue_river:
    case south_pass:
    case green_river:
    case snake_river:
    case grande_ronde:
        usermessage.FillInMessage(0x47f);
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
        usermessage.FillInMessage(0x480);
        break;
    }
    return usermessage.GetFinishedMessage(firstperson);
}
