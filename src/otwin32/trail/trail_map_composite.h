#ifndef OTWIN_TRAIL_MAP_COMPOSITE_H
#define OTWIN_TRAIL_MAP_COMPOSITE_H

#include <stddef.h>
struct DIBObj;

struct RaisedPanel;

// The path resources contain Win16 POINTs, even in the Win95 build.
struct PathPoint {
    short x, y;
};

#pragma pack(push, 4)
struct MapClass {
    DIBObj* mapDIB;
    RaisedPanel* panel;
    struct { long x, y; } pathStart;
    int curPath;
    int curPoint;
    void* pathHandles[4];
    const PathPoint* playerPath;
    const PathPoint* paths[4];
    void* hRedPen;
    int left, top, right, bottom;

    MapClass(void* module, const char* descriptorID);
    ~MapClass();
    void SetPath();
    void Display(void* window, void* dc, int mileMarker);
    void DrawPathPoint(void* dc, int curPoint, int nextPoint);
    void Update(void* window, int mileMarker);
};
#pragma pack(pop)

typedef char MapClassSizeCheck[sizeof(MapClass) == 0x50 ? 1 : -1];
typedef char MapClassPathCheck[offsetof(MapClass, playerPath) == 0x28 ? 1 : -1];
typedef char MapClassPenCheck[offsetof(MapClass, hRedPen) == 0x3c ? 1 : -1];

#endif
