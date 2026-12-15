#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "trail_map_composite.h"

#define RT_MAP_COMPOSITE MAKEINTRESOURCE(0x07d6)
#define RT_MAP_POLYLINE MAKEINTRESOURCE(0x07d9)

struct TrailMapCompositeDescriptor_00406010 {
    short left;
    short top;
    short width;
    short height;
    unsigned short bitmap_resource_id;
    unsigned short polyline_resource_ids[4];
};

enum MapPolyline {
    ViaBridgerAndWallaWalla,
    ViaWallaWalla,
    ViaBridger,
    ViaNeitherFort
};

#define LOAD_MAP_POLYLINE(variant) \
    do { \
        pathHandles[variant] = LoadResource(module, FindResourceA(module, \
            MAKEINTRESOURCE(descriptor->polyline_resource_ids[variant]), \
            RT_MAP_POLYLINE)); \
        if (pathHandles[variant] == 0) { \
            paths[variant] = 0; \
        } else { \
            paths[variant] = static_cast<const PathPoint*>(LockResource(pathHandles[variant])); \
        } \
    } while (0)

#pragma optimize("s", off)
#pragma optimize("t", on)

// Load the map bounds and optional background, then the four routes
// covering the possible stops at Fort Bridger and Fort Walla Walla.
MapClass::MapClass(void* module, LPCSTR descriptor_id)
{
    int load_failed = 0;
    HGLOBAL descriptor_handle = 0;

    if (descriptor_id == 0) {
        load_failed = 1;
    } else {
        HRSRC descriptor_resource = FindResourceA(
            module,
            descriptor_id,
            RT_MAP_COMPOSITE);
        descriptor_handle = LoadResource(module, descriptor_resource);
        if (descriptor_handle == 0) {
            load_failed = 1;
        }
    }

    if (load_failed != 0) {
        PostQuitMessage(0);
        return;
    }

    const TrailMapCompositeDescriptor_00406010* descriptor =
        static_cast<const TrailMapCompositeDescriptor_00406010*>(
            LockResource(descriptor_handle));
    left = descriptor->left;
    top = descriptor->top;
    right = descriptor->left + descriptor->width;
    bottom = descriptor->top + descriptor->height;

    if (descriptor->bitmap_resource_id != 0) {
        mapDIB = new DIBObj(module, 0);
        mapDIB->LoadDIB(
                module,
                descriptor->bitmap_resource_id,
                descriptor->left,
                descriptor->top,
                descriptor->width,
                descriptor->height);
    }

    LOAD_MAP_POLYLINE(ViaBridgerAndWallaWalla);
    LOAD_MAP_POLYLINE(ViaWallaWalla);
    LOAD_MAP_POLYLINE(ViaBridger);
    LOAD_MAP_POLYLINE(ViaNeitherFort);

    curPath = 1;
    curPoint = 0;
    SetPath();
    hRedPen = CreatePen(PS_SOLID, 2, RGB(255, 0, 0));
    FreeResource(descriptor_handle);
}

#undef LOAD_MAP_POLYLINE

// The map retains all four route variants, even though it draws only
// the one chosen for this journey.
MapClass::~MapClass()
{
    FreeResource(pathHandles[0]);
    FreeResource(pathHandles[1]);
    FreeResource(pathHandles[2]);
    FreeResource(pathHandles[3]);
    if (hRedPen)
        DeleteObject(hRedPen);
    delete mapDIB;
}

#pragma optimize("", on)
