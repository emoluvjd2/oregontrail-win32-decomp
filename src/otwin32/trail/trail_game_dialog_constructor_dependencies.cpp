#include "../app/main.h"
// TRVBOX.CPP. TrottyOxClass (Win16 18:1126).
#define WINVER 0x030a
#include "trvbox.h"
#include "usergame.h"

#define RT_TRAVEL_VIEWPORT MAKEINTRESOURCE(0x07d7)

enum WagonBitmapId {
    IDB_CAMP = 0x3b12,
    IDB_BROKEN_AXLE = 0x3b15,
    IDB_BROKEN_WHEEL = 0x3b13,
    IDB_BROKEN_TONGUE = 0x3b14,
    IDB_LOST_OX = 0x3b17,
    IDB_WAGON_FIRE = 0x3b16
};

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#pragma pack(push, 1)

// The DLL stores this 56-byte layout as 16-bit fields even on Win95.
// The live viewport uses full-width coordinates.
struct TrottyOxRes {
    short x;
    short y;
    short width;
    short height;
    short skyTop;
    short skyHeight;
    short groundTop;
    short groundHeight;
    short mountainsTop;
    short mountainsDIBWidth;
    short mountainsHeight;
    short initialMountainOffset;
    unsigned short mountainsRes;
    short grassTop;
    short grassDIBWidth;
    short grassHeight;
    short initialGrassOffset;
    unsigned short grassRes;
    short oxX;
    short oxY;
    short oxWidth;
    short oxHeight;
    unsigned short frameRes[5];
    unsigned short landmarkResID;
};

#pragma pack(pop)

#pragma optimize("s", off)
#pragma optimize("t", on)

// Set up the scrolling trail scene and the wagon pictures drawn over it.
TrottyOxClass::TrottyOxClass(HMODULE hInstance, HWND hWnd, LPCSTR resID)
{
    int resFailed = 0;
    HGLOBAL hGlobal = 0;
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

    TrottyOxRes* oxRes = (TrottyOxRes*)LockResource(hGlobal);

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

#pragma optimize("", on)

typedef char TrottyOxResSize[sizeof(TrottyOxRes) == 56 ? 1 : -1];
