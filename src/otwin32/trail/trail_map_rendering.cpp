// MapClass::DrawPathPoint, 0x00405fb0.
#include <windows.h>
#include "trail_map_composite.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

void MapClass::DrawPathPoint(void* dc, int previous, int nextPoint)
{
    MapClass* map = this;
    int index = nextPoint;
    const PathPoint* next = map->playerPath + index;

    // A zero in either coordinate marks a gap in the path.
    if (next->x != 0 && next->y != 0) {
        const PathPoint* first = map->playerPath + previous;
        MoveToEx(dc, first->x, first->y, 0);

        const PathPoint* points = map->playerPath;
        int y = points[index].y;
        int x = points[index].x;
        LineTo(dc, x, y);
    }
}

#pragma optimize("", on)
