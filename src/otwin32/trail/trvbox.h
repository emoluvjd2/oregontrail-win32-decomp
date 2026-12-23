#ifndef OTWIN_TRVBOX_H
#define OTWIN_TRVBOX_H

#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"

struct RaisedPanel;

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

// TRVBOX.CPP. Field names and order from the Win16 TrottyOxClass record.
// Win95 uses full-width coordinates and a 40-byte DIBObj.
#pragma pack(push, 1)
struct TrottyOxClass {
    HINSTANCE hInstance;
    HWND hWnd;
    RaisedPanel* panel;
    HRGN hSkyRgn, hGroundRgn;
    unsigned int mountainDelay;
    int mountainsX, mountainsY, mountainsWidth, mountainsHeight;
    DIBObj dibMountains;
    int maxMountainOffset, curMountainOffset;
    unsigned int grassDelay;
    int grassX, grassY, grassWidth, grassHeight;
    DIBObj dibGrass;
    int maxGrassOffset, curGrassOffset;
    int oxX, oxY, oxWidth, oxHeight;
    DIBObj oxFrames[5], oxCamp, oxEvents[5];
    int curFrame, pixelsPerMile, landmarkWidth, landmarkHeight, landmarkLoc;
    DIBObj dibLandmark;
    RECT rect;

    int FrameWidth() const {
        return oxFrames[0].rect.right - oxFrames[0].rect.left;
    }
    // The scene shows 65 miles. Reserve the width of the oxen and a
    // two-pixel gap between the team and the next landmark.
    int PixelsPerMile() const {
        return ((rect.right - rect.left) - (FrameWidth() + 2)) / 65;
    }

    TrottyOxClass(HMODULE hInstance, HWND hWnd, LPCSTR resID);
    ~TrottyOxClass();
    void AnimateOx(HDC hDC, unsigned long tics);
    void UpdateColors(int timeOfDay);
    void SetLandmark(HMODULE hInstance, int dibResID);
    void UpdateLandmark(unsigned long tics, unsigned int travelTicsPerDay);
    void DisplayLandmark(HDC hDC, unsigned long tics, unsigned int travelTicsPerDay);
    HBRUSH GetGroundBrush(HDC hDC);
    HBRUSH GetSkyBrush(HDC hDC);
    // The river dialog builds with STRICT. Both builds pass a Win32 DC handle.
    void Display(void* hDC, unsigned long tics, unsigned long travelTics,
                 unsigned int travelTicsPerDay, int timeOfDay, int event);
    void DisplayOx(HDC hDC, unsigned long tics, unsigned long travelTics,
                   unsigned int travelTicsPerDay, int timeOfDay, int event);
    void DisplayRandomEvent(HDC hDC, int event);
    void DisplayWagonCondition(HDC hDC);
};
#pragma pack(pop)

#endif
