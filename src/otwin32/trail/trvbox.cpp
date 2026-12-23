// TRVBOX.CPP. Show the next landmark, trace the route on the map and
// animate the wagon between stops. The Win16 file uses this same order.
#define WINVER 0x030a
#include "../app/main.h"
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "../audio/playback.h"
#include "landmark.h"
#include "trail_display_windows.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/otctrl.h"
#include "trail_map_composite.h"
#include "usergame.h"
#include "../constant.h"
#include "trvbox.h"
#include "travel_settings.h"
#include "../app/video_mode.h"
#include "trail_event_dialog_runtime.h"
#include "trail_event_table.h"

#define RT_LANDMARK_DISPLAY MAKEINTRESOURCE(2003)
#define LANDMARK_TITLE 8000

struct LandmarkDisplayRes {
    short dibX, dibY, dibWidth, dibHeight;
    unsigned short dibResID;
    short titleX, titleY, titleWidth, titleHeight;
    unsigned short titleResID;
};

// Read the image and title rectangles from the landmark descriptor.
// The resource DLL supplies both the pixels and the caption text.
LandmarkDisplay::LandmarkDisplay(
    HMODULE module,
    HWND parent,
    LPCSTR descriptor_id)
{
    int load_failed = 0;
    HGLOBAL descriptor_handle = 0;
    char label_text[100];
    LandmarkDisplayRes* lndMrkRes;

    if (descriptor_id != 0) {
        HRSRC descriptor_resource = FindResourceA(
            module,
            descriptor_id,
            RT_LANDMARK_DISPLAY);
        descriptor_handle = LoadResource(module, descriptor_resource);
        if (descriptor_handle != 0) {
            goto descriptor_loaded;
        }
    }
    load_failed = 1;

descriptor_loaded:
    if (load_failed != 0) {
        MessageBoxA(
            parent,
            OT_TEXT_LOAD_RESOURCE,
            "LandmarkDisplay constructor",
            0);
        PostQuitMessage(0);
    } else {
        lndMrkRes = (LandmarkDisplayRes*)LockResource(descriptor_handle);

        // The descriptor stores two origins and two sizes. Convert the
        // picture and its caption separately to window rectangles.
        dibRect.left = lndMrkRes->dibX;
        dibRect.top = lndMrkRes->dibY;
        dibRect.right = lndMrkRes->dibX + lndMrkRes->dibWidth;
        dibRect.bottom = lndMrkRes->dibY + lndMrkRes->dibHeight;
        titleRect.left = lndMrkRes->titleX;
        titleRect.top = lndMrkRes->titleY;
        titleRect.right = lndMrkRes->titleWidth + lndMrkRes->titleX;
        titleRect.bottom = lndMrkRes->titleHeight + lndMrkRes->titleY;

        landmarkDIB = new DIBObj(module, 0);

        landmarkDIB->LoadDIB(
                (HMODULE)Main::hSuppInst,
                lndMrkRes->dibResID,
                lndMrkRes->dibX,
                lndMrkRes->dibY,
                lndMrkRes->dibWidth,
                lndMrkRes->dibHeight);

        LoadStringA(
            (HMODULE)Main::hSuppInst,
            lndMrkRes->titleResID,
            label_text,
            sizeof label_text - 1);

        int label_top = titleRect.top;
        int label_left = titleRect.left;

        // A child control centers the caption independently of the bitmap.
        // Its bounds come from the title rectangle in the same descriptor.
        hLandmarkTitle = CreateWindowExA(
            0,
            "STATIC",
            label_text,
            WS_CHILD | SS_CENTER,
            label_left,
            label_top,
            titleRect.right - label_left,
            titleRect.bottom - label_top,
            parent,
            (HMENU)LANDMARK_TITLE,
            module,
            0);

        FreeResource(descriptor_handle);
    }
}

// The parent window destroys the title control. We own the bitmap.
LandmarkDisplay::~LandmarkDisplay()
{
    delete landmarkDIB;
}

// Draw the landmark bitmap before showing its title window.
void LandmarkDisplay::Display(void*, void* dc)
{
    landmarkDIB->Display(dc, 0, 0);

    if (IsWindowVisible(hLandmarkTitle) == 0) {
        ShowWindow(hLandmarkTitle, SW_SHOW);
    }
}

// Hide the landmark title. The bitmap is drawn separately.
void LandmarkDisplay::Hide()
{
    ShowWindow(hLandmarkTitle, SW_HIDE);
}

// Look up the cue for the current landmark. The CD edition uses the
// wave filename directly. Other editions substitute the .mid extension.
void LandmarkDisplay::PlayTune(void* owner)
{
    char clip_name[20];

    if (Main::musicOn != 0) {
        if (Main::cdROMversion != 0) {
            StopMidi();
            LoadStringA(
                Main::hSuppInst,
                (unsigned int)CLandmark::landmark->GetWaveNameID(),
                clip_name,
                sizeof clip_name - 1);
            OpenMCI(owner, clip_name);
            PlayMCI();
            return;
        }

        CloseMidi();
        LoadStringA(
            Main::hSuppInst,
            (unsigned int)CLandmark::landmark->GetWaveNameID(),
            clip_name,
            sizeof clip_name - 1);
        // Replace the four-character extension in the resource name.
        clip_name[strlen(clip_name) - 4] = '\0';
        strcat(clip_name, ".mid");
        OpenMidi(owner, clip_name);
        PlayMidi(0);
    }
}

// When the caller keeps the current title, change only the picture.
void LandmarkDisplay::Set(
    unsigned int bitmap_resource_id,
    unsigned int label_string_id,
    int preserve_label_visibility)
{
    char text[100];
    LandmarkDisplay* display = this;

    LoadStringA(Main::hSuppInst, label_string_id, text, sizeof text - 1);
    if (preserve_label_visibility == 0) {
        ShowWindow(display->hLandmarkTitle, SW_HIDE);
        SetWindowTextA(display->hLandmarkTitle, text);
    }

    display->landmarkDIB->LoadDIB(
        Main::hSuppInst,
        static_cast<unsigned short>(bitmap_resource_id),
        0,
        0,
        0,
        0);
}

// Start with a clean map, then trace the route to the current mile marker.
void MapClass::Display(void* window, void* dc, int mileMarker)
{
    if (mapDIB)
        mapDIB->Display(dc, 0, 0);
    curPoint = 0;
    Update(window, mileMarker);
}

// Connect the last two points along the party's route.
void MapClass::DrawPathPoint(void* dc, int previous, int nextPoint)
{
    const PathPoint* next = playerPath + nextPoint;

    // A zero in either coordinate marks a gap in the path.
    if (next->x != 0 && next->y != 0) {
        const PathPoint* first = playerPath + previous;
        MoveToEx(dc, first->x, first->y, 0);

        const PathPoint* points = playerPath;
        int y = points[nextPoint].y;
        int x = points[nextPoint].x;
        LineTo(dc, x, y);
    }
}

#define RT_MAP_COMPOSITE MAKEINTRESOURCE(2006)
#define RT_MAP_POLYLINE MAKEINTRESOURCE(2009)

// The resource keeps Win16 coordinates even on Win95. Its last five
// words identify the background and the four possible routes.
struct MapRes {
    short x, y, width, height;
    unsigned short dibResID;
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

    const MapRes* descriptor = (const MapRes*)LockResource(descriptor_handle);
    left = descriptor->x;
    top = descriptor->y;
    right = descriptor->x + descriptor->width;
    bottom = descriptor->y + descriptor->height;

    // A route can be drawn without a separate background image. Its
    // bounds still come from the map descriptor.
    if (descriptor->dibResID != 0) {
        mapDIB = new DIBObj(module, 0);
        mapDIB->LoadDIB(
                module,
                descriptor->dibResID,
                descriptor->x,
                descriptor->y,
                descriptor->width,
                descriptor->height);
    }

    // Each fort is optional. Keep all four paths so SetPath can select
    // the one that follows the stops made by this party.
    LOAD_MAP_POLYLINE(ViaBridgerAndWallaWalla);
    LOAD_MAP_POLYLINE(ViaWallaWalla);
    LOAD_MAP_POLYLINE(ViaBridger);
    LOAD_MAP_POLYLINE(ViaNeitherFort);

    curPath = 1;  // Route numbers start at one, array indices at zero.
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

// The Green River cutoff skips Fort Bridger. The Dalles cutoff
// skips Fort Walla Walla. Start by assuming both shortcuts, then
// rule out each one when the corresponding fort appears in the
// trip history or is the party's next stop.

void MapClass::SetPath()
{
    int i;
    int greenRiverCutoff = 1;
    int theDallesCutoff = 1;
    short visited[20];

    memcpy(visited, CUserGame::usergame->GetTripHistory(), sizeof visited);
    if (CUserGame::usergame->GetTotalLandmarks() > 0) {
        // The first seven stops precede either choice.
        for (i = 7; i < CUserGame::usergame->GetTotalLandmarks(); ++i) {
            if (visited[i] == fort_bridger)
                greenRiverCutoff = 0;
            else if (visited[i] == fort_walla_walla)
                theDallesCutoff = 0;
        }
    }

    if (CUserGame::usergame->GetNextLandmark() == fort_bridger)
        greenRiverCutoff = 0;
    else if (CUserGame::usergame->GetNextLandmark() == fort_walla_walla)
        theDallesCutoff = 0;

    // The path numbers follow the order in the map descriptor.
    if (greenRiverCutoff) {
        if (theDallesCutoff) {
            curPath = 4;
            playerPath = paths[ViaNeitherFort];
        } else {
            curPath = 2;
            playerPath = paths[ViaWallaWalla];
        }
    } else {
        if (theDallesCutoff) {
            curPath = 3;
            playerPath = paths[ViaBridger];
        } else {
            curPath = 1;
            playerPath = paths[ViaBridgerAndWallaWalla];
        }
    }
}

// Extend the red path by one point per ten miles. curPoint is the last point drawn.
void MapClass::Update(void* window, int mileMarker)
{
    enum { milesPerPoint = 10, lastPoint = 207 };
    int nextPoint;
    int i;
    HDC dc = GetDC(window);

    SelectPalette(dc, Main::hPal, FALSE);
    RealizePalette(dc);
    SelectObject(dc, hRedPen);

    int numPts = mileMarker / milesPerPoint;
    if (numPts > lastPoint)
        numPts = lastPoint;

    i = curPoint;
    if (numPts > i) {
        while (numPts > ++i) {
            nextPoint = i;
            DrawPathPoint(dc, nextPoint - 1, nextPoint);
        }
        curPoint = numPts - 1;
    }
    ReleaseDC(window, dc);
}

// Animate the team and draw the scrolling trail.

const int ox_mountain_delay = 10;
const int ox_grass_delay = 4;
const int ox_wagon_delay = 4;

// Advance the five wagon frames and scroll the grass and mountains at
// different speeds. The daily mileage sets the delay between steps.
void TrottyOxClass::AnimateOx(HDC hDC, unsigned long tics)
{
    int divideBy;
    const int speed_normal = 5;
    divideBy = CUserGame::usergame->GetMilesToday() / speed_normal;

    if ((tics % ox_wagon_delay) == 0) {
        ++curFrame;
        curFrame %= 5;
    }

    oxFrames[curFrame].Display(hDC, 0, 0);

    if (divideBy > 0) {
        grassDelay = ox_grass_delay / divideBy + 1;
    } else {
        grassDelay = ox_grass_delay;
    }

    if ((tics % grassDelay) == 0) {
        int x;
        const int offset = curGrassOffset;
        x = 1;
        if (offset) {
            x = offset;
        }
        dibGrass.Display(hDC, x, 0);
        curGrassOffset -= 2;
        if (curGrassOffset < 0) {
            curGrassOffset = grassWidth - 2;
        }
    }

    if (divideBy > 0) {
        mountainDelay = ox_mountain_delay / divideBy + 1;
    } else {
        mountainDelay = ox_mountain_delay;
    }

    if ((tics % mountainDelay) == 0) {
        dibMountains.Display(hDC, curMountainOffset, 0);
        --curMountainOffset;
        if (curMountainOffset < 0) {
            curMountainOffset = mountainsWidth - 1;
        }
    }
}

// Paint the landscape behind the team. A grass offset of zero starts at column one.
void TrottyOxClass::Display(
    HDC hDC, unsigned long tics, unsigned long travelTics,
    unsigned int travelTicsPerDay, int timeOfDay, int event)
{
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    UpdateColors(timeOfDay);

    HBRUSH hBrush = GetSkyBrush(hDC);
    FillRgn(hDC, hSkyRgn, hBrush);
    DeleteObject(hBrush);

    hBrush = GetGroundBrush(hDC);
    FillRgn(hDC, hGroundRgn, hBrush);
    DeleteObject(hBrush);

    dibMountains.Display(hDC, curMountainOffset, 0);
    int source_x = curGrassOffset;
    int ground_source_x = 1;
    if (source_x != 0) {
        ground_source_x = source_x;
    }

    dibGrass.Display(hDC, ground_source_x, 0);
    DisplayOx(hDC, tics, travelTics, travelTicsPerDay, timeOfDay, event);
}

// Clip the landmark to the left edge of the window as it comes into view.
void TrottyOxClass::DisplayLandmark(HDC hDC, unsigned long tics,
                                    unsigned int travelTicsPerDay)
{
    UpdateLandmark(tics, travelTicsPerDay);

    int left = rect.left;
    int landmarkX = landmarkLoc;
    if (rect.left < landmarkLoc) {
        HBRUSH hGroundBrush;
        DIBRect fillRect;
        int right;

        dibLandmark.x = static_cast<short>(landmarkX);
        dibLandmark.Display(hDC, 0, 0);
        hGroundBrush = GetGroundBrush(hDC);
        fillRect = dibLandmark.rect;
        right = landmarkLoc;
        fillRect.left = rect.left;
        fillRect.right = right;
        FillRect(hDC, (LPCRECT)&fillRect, hGroundBrush);
        DeleteObject(hGroundBrush);
        return;
    }

    short clipped_width = dibLandmark.width;
    const int dibWidth = clipped_width;
    if (left < landmarkLoc + dibWidth) {
        clipped_width = static_cast<short>(
            clipped_width - static_cast<short>(left));
        clipped_width = static_cast<short>(
            clipped_width + static_cast<short>(landmarkX));
        dibLandmark.x = static_cast<short>(left);
        dibLandmark.width = clipped_width;
        dibLandmark.Display(
            hDC, dibWidth - static_cast<int>(clipped_width), 0);
        dibLandmark.width = static_cast<short>(dibWidth);
    }
}

// The wagon animation uses elapsed ticks. Only the moving wagon
// passes elapsed travel ticks to the landmark display.
void TrottyOxClass::DisplayOx(
    HDC hDC, unsigned long tics, unsigned long travelTics,
    unsigned int travelTicsPerDay, int timeOfDay, int event)
{
    if (event > 0) {
        DisplayRandomEvent(hDC, event);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
    } else if (CUserGame::usergame->GetWagonCondition() == wagonOK && CUserGame::usergame->GetOxen() > 0) {
        if (travelTicsPerDay > travelTics) {
            AnimateOx(hDC, tics);
            DisplayLandmark(hDC, travelTics, travelTicsPerDay);
        } else {
            oxCamp.Display(hDC, 0, 0);
            DisplayLandmark(hDC, 0, travelTicsPerDay);
        }
    } else {
        DisplayWagonCondition(hDC);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
    }

    if (ScreenMode::video_256 != 0) {
        UpdateColors(timeOfDay);
    }
}

// DisplayOx uses the argument to select this path. The actual picture
// follows the active message, even if the caller passed a different ID.
void TrottyOxClass::DisplayRandomEvent(HDC hDC, int event)
{
    switch (CurrentEvent::currentevent.eventID) {
    case kBrokenAxleEvent:
        oxEvents[0].Display(hDC, 0, 0);
        return;
    case kBrokenTongueEvent:
        oxEvents[2].Display(hDC, 0, 0);
        return;
    case kBrokenWheelEvent:
        oxEvents[1].Display(hDC, 0, 0);
        return;
    case kLostOxEvent:
        oxEvents[3].Display(hDC, 0, 0);
        return;
    case kLostTrailEvent:
    case kWrongTrailEvent:
    {
        // Losing the trail erases the wagon from the ground region.
        HBRUSH hBrush = GetGroundBrush(hDC);
        FillRgn(hDC, hGroundRgn, hBrush);
        DeleteObject(hBrush);
        return;
    }
    case kWagonFireEvent:
        oxEvents[4].Display(hDC, 0, 0);
        return;
    }

    if (CUserGame::usergame->GetOxen() <= 0) {
        oxEvents[3].Display(hDC, 0, 0);
        return;
    }

    oxFrames[curFrame].Display(hDC, 0, 0);
}

// Show camp during rest or waiting. Otherwise show just the first
// problem in priority order. A delay alone has no picture.
void TrottyOxClass::DisplayWagonCondition(HDC hDC)
{
    unsigned short condition = CUserGame::usergame->GetWagonCondition();
    if ((condition & (resting | waiting)) == 0) {
        if (CUserGame::usergame->Oxen <= 0) {
            oxEvents[3].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needwheel) != 0) {
            oxEvents[1].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needtongue) != 0) {
            oxEvents[2].Display(hDC, 0, 0);
            return;
        }
        if ((condition & needaxle) == 0) {
            return;
        }

        oxEvents[0].Display(hDC, 0, 0);
        return;
    }

    oxCamp.Display(hDC, 0, 0);
}

// Use the animated ground entry on palette displays. Other displays
// get the nearest available color to the current shade.
HBRUSH TrottyOxClass::GetGroundBrush(HDC hDC)
{
    if (ScreenMode::video_256 != 0) {
        return CreateSolidBrush(PALETTEINDEX(ScreenMode::kGroundPaletteIndex));
    }

    return CreateSolidBrush(GetNearestColor(hDC, RGB(58, 250, 0)));
}

// The sky has its own animated entry and fades independently.
HBRUSH TrottyOxClass::GetSkyBrush(HDC hDC)
{
    if (ScreenMode::video_256 != 0) {
        return CreateSolidBrush(PALETTEINDEX(ScreenMode::kSkyPaletteIndex));
    }

    return CreateSolidBrush(GetNearestColor(hDC, RGB(99, 215, 250)));
}

#define RT_TRAVEL_VIEWPORT MAKEINTRESOURCE(2007)

enum WagonBitmapId {
    IDB_CAMP = 15122,
    IDB_BROKEN_AXLE = 15125,
    IDB_BROKEN_WHEEL = 15123,
    IDB_BROKEN_TONGUE = 15124,
    IDB_LOST_OX = 15127,
    IDB_WAGON_FIRE = 15126
};

// Set up the scrolling trail scene and the wagon pictures drawn over it.
TrottyOxClass::TrottyOxClass(HMODULE hInstance, HWND hWnd, LPCSTR resID)
{
    int resFailed = 0;
    HGLOBAL hGlobal = 0;
    TrottyOxRes *oxRes;
    if (resID == 0) {
        resFailed = 1;
    } else {
        hGlobal = LoadResource(
            hInstance, FindResourceA(hInstance, resID, RT_TRAVEL_VIEWPORT));
        if (hGlobal == 0) {
            resFailed = 1;
        }
    }

    if (resFailed != 0) {
        MessageBoxA(
            hWnd,
            OT_TEXT_LOAD_RESOURCE,
            "TrottyOxClass constructor",
            0);
        PostQuitMessage(0);
        return;
    }

    oxRes = (TrottyOxRes*)LockResource(hGlobal);

    rect.left = oxRes->x;
    rect.top = oxRes->y;
    rect.right = oxRes->x + oxRes->width;
    rect.bottom = oxRes->y + oxRes->height;

    hSkyRgn = CreateRectRgn(
        rect.left,
        oxRes->skyTop,
        rect.right,
        oxRes->skyTop + oxRes->skyHeight);
    hGroundRgn = CreateRectRgn(
        rect.left,
        oxRes->groundTop,
        rect.right,
        oxRes->groundTop + oxRes->groundHeight);

    // Keep the full bitmap widths for scrolling. Each draw shows only
    // the viewport-width slice beginning at the current strip offset.
    if (oxRes->mountainsRes != 0) {
        mountainsWidth = oxRes->mountainsDIBWidth;
        curMountainOffset = oxRes->initialMountainOffset;
        dibMountains.LoadDIB(
            hInstance,
            oxRes->mountainsRes,
            (short)rect.left,
            oxRes->mountainsTop,
            oxRes->mountainsDIBWidth,
            oxRes->mountainsHeight);
    }
    dibMountains.width = oxRes->width;

    if (oxRes->grassRes != 0) {
        grassWidth = oxRes->grassDIBWidth;
        curGrassOffset = oxRes->initialGrassOffset;
        grassY = oxRes->grassTop;
        grassHeight = oxRes->grassHeight;
        dibGrass.LoadDIB(
            hInstance,
            oxRes->grassRes,
            (short)rect.left,
            oxRes->grassTop,
            oxRes->grassDIBWidth,
            oxRes->grassHeight);
        dibGrass.width = oxRes->width;
    }

    oxX = oxRes->oxX;
    oxY = oxRes->oxY;
    oxWidth = oxRes->oxWidth;
    oxHeight = oxRes->oxHeight;

    for (int i = 0; i < 5; ++i) {
        oxFrames[i].LoadDIB(
            hInstance, oxRes->frameRes[i],
            (short)oxX, (short)oxY, (short)oxWidth, (short)oxHeight);
    }

    // The resource lists five walking frames. Camp and the five event
    // pictures have fixed IDs independent of the walking sequence.
    curFrame = 0;
    oxCamp.LoadDIB(
        hInstance, (unsigned short)IDB_CAMP,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);
    oxEvents[0].LoadDIB(
        hInstance, (unsigned short)IDB_BROKEN_AXLE,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);
    oxEvents[1].LoadDIB(
        hInstance, (unsigned short)IDB_BROKEN_WHEEL,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);
    oxEvents[2].LoadDIB(
        hInstance, (unsigned short)IDB_BROKEN_TONGUE,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);
    oxEvents[3].LoadDIB(
        hInstance, (unsigned short)IDB_LOST_OX,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);
    oxEvents[4].LoadDIB(
        hInstance, (unsigned short)IDB_WAGON_FIRE,
        (short)oxX, (short)oxY,
        (short)oxWidth, (short)oxHeight);

    if (oxRes->landmarkResID != 0) {
        dibLandmark.LoadRes(Main::hSuppInst, oxRes->landmarkResID);

        pixelsPerMile = PixelsPerMile();
        int pixelDistance = CUserGame::usergame->MilesToNextLandmark() * pixelsPerMile;
        // At arrival the landmark's right edge sits two pixels left
        // of the oxen. Start farther left by the distance still to go.
        int finalLoc = oxX - 2;
        if (pixelDistance > 0) {
            landmarkLoc = (finalLoc - dibLandmark.width) - pixelDistance;
        } else {
            landmarkLoc = finalLoc - dibLandmark.width;
        }
    }

    FreeResource(hGlobal);
}

// The bitmap members release their own data. The two regions are ours.
TrottyOxClass::~TrottyOxClass()
{
    if (hSkyRgn != 0) {
        DeleteObject(hSkyRgn);
    }

    DeleteObject(hGroundRgn);
}

// Shift the landmark left by the remaining miles times the map scale.
// Its right edge stops two pixels short of the oxen at the destination.
void TrottyOxClass::SetLandmark(HMODULE hInstance, int dibResID)
{
    if (dibResID != 0) {
        dibLandmark.LoadRes(hInstance, (short)dibResID);
    }

    pixelsPerMile = PixelsPerMile();
    const int pixelDistance = CUserGame::usergame->MilesToNextLandmark() * pixelsPerMile;
    const int finalLoc = oxX - 2;
    if (pixelDistance > 0) {
        landmarkLoc = finalLoc - pixelDistance - dibLandmark.width;
    } else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }
}

// Estimate progress between daily mileage updates. At the destination
// the right edge of the picture stops two pixels short of the oxen.
void TrottyOxClass::UpdateLandmark(unsigned long tics, unsigned int travelTicsPerDay)
{
    const int oldLoc = landmarkLoc;
    const int estMilesToLandmark = CUserGame::usergame->MilesToNextLandmark() -
        (unsigned int)(CUserGame::usergame->GetMilesToday() * tics) / travelTicsPerDay;

    pixelsPerMile = PixelsPerMile();
    const int pixelDistance = estMilesToLandmark * pixelsPerMile;
    const int finalLoc = oxX - 2;
    if (pixelDistance > 0) {
        landmarkLoc = (finalLoc - pixelDistance) - dibLandmark.width;
    } else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }
    // DisplayOx can pass zero ticks for an event. Never back up the picture,
    // and let it catch up by at most four pixels in one frame.
    if (landmarkLoc < oldLoc) {
        landmarkLoc = oldLoc;
    }

    const int maxLoc = oldLoc + 4;
    if (landmarkLoc > maxLoc) {
        landmarkLoc = maxLoc;
    }
}

// Change the two reserved palette entries used by the ground and sky.
// A fade reads the previous sky color back, so each call advances one step.
void TrottyOxClass::UpdateColors(int timeOfDay)
{
    int fadeInc;
    PALETTEENTRY* palEntry;

    // RGB sets the first three bytes. AnimatePalette reads the same
    // bytes as red, green and blue, then uses the fourth for flags.
    union {
        PALETTEENTRY entry;
        COLORREF color;
    } sample;

    if (ScreenMode::video_256 == 0) {
        return;
    }

    // A longer half-day means more ticks and smaller changes per call.
    fadeInc = 64 / Main::simSpeed;

    // Snow on the ground takes priority over accumulated rain.
    if (CUserGame::usergame->GetAccumsnow() > 0) {
        sample.color = RGB(252, 252, 255);
    } else if (CUserGame::usergame->GetAccumrain() > 20) {
        sample.color = RGB(58, 250, 0);
    } else {
        sample.color = RGB(220, 170, 0);
    }

    palEntry = &sample.entry;
    palEntry->peFlags = PC_RESERVED;
    AnimatePalette(Main::hPal, ScreenMode::kGroundPaletteIndex, 1, palEntry);

    if (timeOfDay == sunset && CUserGame::usergame->GetWagonCondition() == wagonOK) {
        GetPaletteEntries(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, &sample.entry);
        palEntry = &sample.entry;

        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            if (palEntry->peRed > fadeInc) {
                palEntry->peRed -= fadeInc;
            } else {
                palEntry->peRed = 0;
            }

            if (palEntry->peGreen > fadeInc) {
                palEntry->peGreen -= fadeInc;
            } else {
                palEntry->peGreen = 0;
            }

            // Keep a blue sky until both other channels have faded.
            if (palEntry->peRed < fadeInc && palEntry->peGreen < fadeInc) {
                if (palEntry->peBlue > fadeInc) {
                    palEntry->peBlue -= fadeInc;
                } else {
                    palEntry->peBlue = 0;
                }
            }
        } else {
            if (palEntry->peRed > (fadeInc / 2)) {
                palEntry->peRed -= fadeInc / 2;
            } else {
                palEntry->peRed = 0;
            }

            if (palEntry->peGreen > (fadeInc / 2)) {
                palEntry->peGreen -= fadeInc / 2;
            } else {
                palEntry->peGreen = 0;
            }

            if (palEntry->peBlue > (fadeInc / 2)) {
                palEntry->peBlue -= fadeInc / 2;
            } else {
                palEntry->peBlue = 0;
            }
        }
    } else if (timeOfDay == night && CUserGame::usergame->GetWagonCondition() == wagonOK) {
        GetPaletteEntries(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, &sample.entry);
        palEntry = &sample.entry;

        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            // Restore blue fully before bringing back red and green.
            if (palEntry->peBlue != 250) {
                if (palEntry->peBlue < 250 - fadeInc * 2) {
                    palEntry->peBlue += fadeInc * 2;
                } else {
                    palEntry->peBlue = 250;
                }
            } else {
                if (palEntry->peRed < 99 - fadeInc * 2) {
                    palEntry->peRed += fadeInc * 2;
                } else {
                    palEntry->peRed = 99;
                }

                if (palEntry->peGreen < 215 - fadeInc * 2) {
                    palEntry->peGreen += fadeInc * 2;
                } else {
                    palEntry->peGreen = 215;
                }
            }
        } else {
            // Gray can overshoot for one frame. The test precedes
            // the addition, so a step of 16 takes 192 to 208, then 200.
            if (palEntry->peRed < 200) {
                palEntry->peRed += fadeInc;
            } else {
                palEntry->peRed = 200;
            }

            if (palEntry->peGreen < 200) {
                palEntry->peGreen += fadeInc;
            } else {
                palEntry->peGreen = 200;
            }

            if (palEntry->peBlue < 200) {
                palEntry->peBlue += fadeInc;
            } else {
                palEntry->peBlue = 200;
            }
        }
    } else {
        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            sample.color = RGB(99, 215, 250);
        } else {
            sample.color = RGB(200, 200, 200);
        }
        palEntry = &sample.entry;
    }

    palEntry->peFlags = PC_RESERVED;
    AnimatePalette(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, palEntry);
}
