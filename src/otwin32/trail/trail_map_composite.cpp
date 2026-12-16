#include <windows.h>
#include "../graphics/otctrl.h"
#include "trail_map_composite.h"

#define RT_MAP_COMPOSITE MAKEINTRESOURCE(2006)
#define RT_MAP_POLYLINE MAKEINTRESOURCE(2009)

// The map starts with the same four signed coordinates as a panel.
// The remaining five words identify its bitmap and the four possible routes.
struct MapRes {
    RaisedPanelRes bounds;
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

    const MapRes* descriptor =
        static_cast<const MapRes*>(
            LockResource(descriptor_handle));
    left = descriptor->bounds.x;
    top = descriptor->bounds.y;
    right = descriptor->bounds.x + descriptor->bounds.width;
    bottom = descriptor->bounds.y + descriptor->bounds.height;

    // A route can be drawn without a separate background image. Its
    // bounds still come from the map descriptor.
    if (descriptor->bitmap_resource_id != 0) {
        mapDIB = new DIBObj(module, 0);
        mapDIB->LoadDIB(
                module,
                descriptor->bitmap_resource_id,
                descriptor->bounds.x,
                descriptor->bounds.y,
                descriptor->bounds.width,
                descriptor->bounds.height);
    }

    // Each fort is optional. Keep all four paths so SetPath can select
    // the one that follows the stops made by this party.
    LOAD_MAP_POLYLINE(ViaBridgerAndWallaWalla);
    LOAD_MAP_POLYLINE(ViaWallaWalla);
    LOAD_MAP_POLYLINE(ViaBridger);
    LOAD_MAP_POLYLINE(ViaNeitherFort);

    curPath = ViaWallaWalla;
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
    FreeResource(pathHandles[ViaBridgerAndWallaWalla]);
    FreeResource(pathHandles[ViaWallaWalla]);
    FreeResource(pathHandles[ViaBridger]);
    FreeResource(pathHandles[ViaNeitherFort]);
    if (hRedPen)
        DeleteObject(hRedPen);
    delete mapDIB;
}
