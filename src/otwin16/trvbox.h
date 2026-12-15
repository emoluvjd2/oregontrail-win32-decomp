#ifndef OTWIN16_TRVBOX_H
#define OTWIN16_TRVBOX_H

#include "otctrl.h"

// The travel dialog draws three views. Each has a resource describing
// its position and the images it needs. The resource stores pixel sizes.
// The display classes also keep the resulting rectangle for clipping.

#define RT_LANDMARK_DISPLAY MAKEINTRESOURCE(2003)
#define RT_MAP_COMPOSITE    MAKEINTRESOURCE(2006)
#define RT_TRAVEL_VIEWPORT  MAKEINTRESOURCE(2007)
#define RT_MAP_POLYLINE     MAKEINTRESOURCE(2009)

// A landmark picture and its title occupy separate rectangles.
// The bitmap and string IDs refer to the support DLL.

struct LandmarkDisplayRes {
    int dibX;
    int dibY;
    int dibWidth;
    int dibHeight;
    unsigned int dibResID;
    int titleX;
    int titleY;
    int titleWidth;
    int titleHeight;
    unsigned int titleResID;
};
typedef char LandmarkDisplayResSize[sizeof(LandmarkDisplayRes) == 20 ? 1 : -1];

class LandmarkDisplay {
    DIBObj *landmarkDIB;
    HWND hLandmarkTitle;
    RaisedPanel *dibPanel;
    RaisedPanel *titlePanel;
    tagRECT dibRect;
    tagRECT titleRect;

public:
    LandmarkDisplay(HINSTANCE hInstance, HWND hWnd, unsigned int resID);
    ~LandmarkDisplay();

    // Display draws the bitmap and shows the title control.
    // Hide affects only the control.
    void Display(HWND hDlg, HDC hDC);
    void Hide();
    void PlayTune(HWND hDlg);

    // A refresh reloads the image without replacing the title text.
    int Set(unsigned int dibResID, unsigned int strResID, int refresh);
};
typedef char LandmarkDisplaySize[sizeof(LandmarkDisplay) == 30 ? 1 : -1];

// The route map uses a common background. Each path resource is an
// array of points that trace one possible route on that background.
//
// Path 1 passes both Fort Bridger and Fort Walla Walla.
// Path 2 takes the Green River cutoff and visits Fort Walla Walla.
// Path 3 visits Fort Bridger and takes the cutoff to The Dalles.
// Path 4 takes both cutoffs.

struct MapRes {
    int x;
    int y;
    int width;
    int height;
    unsigned int dibResID;
    unsigned int path1ResID;
    unsigned int path2ResID;
    unsigned int path3ResID;
    unsigned int path4ResID;
};
typedef char MapResSize[sizeof(MapRes) == 18 ? 1 : -1];

// SetPath considers both the trip history and the next landmark.
// A fort can be on the selected route before the party reaches it.
// Display redraws the map and the route traveled so far. Update adds
// newly reached points, counting at most 207 points on the selected path.
// Travel excludes the map rectangle when redrawing the background.

class MapClass {
    DIBObj *mapDIB;
    RaisedPanel *panel;
    tagPOINT pathStart;
    int curPath;

    // Last point drawn on playerPath, one point per ten miles.
#if __BORLANDC__ >= 0x500
    // BC5 uses a different instruction for the signed decrement in Update.
    unsigned int curPoint;
#else
    int curPoint;
#endif

    // Each loaded path stays locked until the map is destroyed.
    // playerPath points into the currently selected path resource.
    HGLOBAL hPath1, hPath2;
    HGLOBAL hPath3, hPath4;
    tagPOINT *playerPath;
    tagPOINT *path1, *path2, *path3, *path4;
    HPEN hRedPen;

    void DrawPathPoint(HDC hDC, int curPoint, int nextPoint);

public:
    tagRECT rect;

    MapClass(HINSTANCE hInstance, unsigned int resID);
    ~MapClass();

    void Display(HWND hDlg, HDC hDC, int mileMarker);
    void SetPath();
    void Update(HWND hWnd, int mileMarker);
};
typedef char MapSize[sizeof(MapClass) == 54 ? 1 : -1];

// The moving landmark stops just short of the wagon. Its actual scale
// depends on the width of the travel view and the visible range.
const int ox_pixelspermile = 2;
const int ox_wagon_space = 2;

const int ox_mountain_delay = 10;
const int ox_grass_delay = 4;
const int ox_wagon_delay = 4;

// Sky and ground span the full view. The mountains and grass scroll
// independently. Their bitmap widths can exceed the width of the view.
//
// The five ox images form the walking cycle. The camp and event images
// have fixed IDs and use the same destination rectangle.
//
// landmarkResID selects a DIB descriptor in the support DLL.
// An initial landmark is optional.

struct TrottyOxRes {
    int x;
    int y;
    int width;
    int height;

    int skyTop;
    int skyHeight;
    int groundTop;
    int groundHeight;

    int mountainsTop;
    int mountainsDIBWidth;
    int mountainsHeight;
    int initialMountainOffset;
    unsigned int mountainsRes;

    int grassTop;
    int grassDIBWidth;
    int grassHeight;
    int initialGrassOffset;
    unsigned int grassRes;

    int oxX;
    int oxY;
    int oxWidth;
    int oxHeight;
    unsigned int frameRes[5];
    unsigned int landmarkResID;
};
typedef char TrottyOxResSize[sizeof(TrottyOxRes) == 56 ? 1 : -1];

// The wagon stays fixed on the screen. The scenery scrolls behind it
// and the approaching landmark moves according to the miles remaining.
// The walking cycle pauses in camp and during an event.

class TrottyOxClass {
    HINSTANCE hInstance;
    HWND hWnd;
    RaisedPanel *panel;
    HRGN hSkyRgn, hGroundRgn;

    int mountainDelay;
    int mountainsX, mountainsY, mountainsWidth, mountainsHeight;
    DIBObj dibMountains;
    int maxMountainOffset, curMountainOffset;

    int grassDelay;
    int grassX, grassY, grassWidth, grassHeight;
    DIBObj dibGrass;
    int maxGrassOffset, curGrassOffset;

    int oxX, oxY, oxWidth, oxHeight;
    DIBObj oxFrames[5];
    DIBObj oxCamp;
    DIBObj oxEvents[5];
    int curFrame;

    int pixelsPerMile;
    int landmarkWidth, landmarkHeight, landmarkLoc;
    DIBObj dibLandmark;

    void AnimateOx(HDC hDC, unsigned long tics);
    void DisplayLandmark(HDC hDC, unsigned long tics, int travelTicsPerDay);
    void DisplayWagonCondition(HDC hDC);
    void DisplayRandomEvent(HDC hDC, int event);
    HBRUSH GetSkyBrush(HDC hDC);
    HBRUSH GetGroundBrush(HDC hDC);
    void UpdateLandmark(unsigned long tics, int travelTicsPerDay);
    void UpdateColors(int timeOfDay);

public:
    // Travel excludes this area while redrawing the rest of the window.
    tagRECT rect;

    TrottyOxClass(HINSTANCE hInstance, HWND hWnd, unsigned int resID);
    ~TrottyOxClass();

    void Display(HDC hDC, unsigned long tics, unsigned long travelTics,
                 int travelTicsPerDay, int timeOfDay, int event);
    void DisplayOx(HDC hDC, unsigned long tics, unsigned long travelTics,
                   int travelTicsPerDay, int timeOfDay, int event);
    void WeatherMask(HDC hDC, unsigned int bmpRes);
    void SetLandmark(unsigned int hInstance, unsigned int dibResID);
};
typedef char OxSize[sizeof(TrottyOxClass) == 458 ? 1 : -1];

#endif
