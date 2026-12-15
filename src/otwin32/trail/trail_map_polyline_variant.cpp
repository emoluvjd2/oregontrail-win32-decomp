// MapClass::SetPath, 0x00406290.
#include "trail_map_composite.h"
#include "usergame.h"
#include <string.h>
#pragma intrinsic(memcpy)

#pragma optimize("s", off)
#pragma optimize("t", on)

void MapClass::SetPath()
{
    MapClass* map = this;
    int greenRiverCutoff = 1;
    int theDallesCutoff = greenRiverCutoff;
    // The first seven legs precede the fork at Fort Bridger.
    short visited[20];
    memcpy(visited, CUserGame::usergame->GetTripHistory(), sizeof(visited));

    {
        short route_count = CUserGame::usergame->GetTotalLandmarks();
        if (route_count > 0 && route_count > 7) {
            short* history = visited + 7;
            int count = route_count - 7;
            do {
                short route = *history;
                if (route == 8) {
                    greenRiverCutoff = 0;
                } else if (route == 0x0f) {
                    theDallesCutoff = 0;
                }
                ++history;
                --count;
            } while (count != 0);
        }
    }

    {
        short current_route = CUserGame::usergame->GetNextLandmark();
        if (current_route == 8) {
            greenRiverCutoff = 0;
        } else if (current_route == 0x0f) {
            theDallesCutoff = 0;
        }
    }

    if (greenRiverCutoff) {
        if (theDallesCutoff) {
            map->playerPath = map->paths[3];
            map->curPath = 4;
            return;
        }
        map->playerPath = map->paths[1];
        map->curPath = 2;
        return;
    }
    if (theDallesCutoff) {
        map->playerPath = map->paths[2];
        map->curPath = 3;
        return;
    }
    map->playerPath = map->paths[0];
    map->curPath = 1;
}

#pragma optimize("", on)
