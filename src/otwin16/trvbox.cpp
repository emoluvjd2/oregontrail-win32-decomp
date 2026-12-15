// TRVBOX.CPP. The route map, landmark and wagon displays share one unit.
#include "oregon.h"
#include "trvbox.h"
#include "gamevars.h"
#include "app/display_mode.h"
#include "landmark.h"
#include "trail/route.h"
#include "rndevent.h"
#include "trail/events.h"
#include <string.h>
#include "midi.h"
// LandmarkDisplay manages the picture and its caption. MapClass
// tracks mileage on the chosen route. TrottyOxClass draws the wagon
// and scrolls the landscape as time advances.

// Event numbers and application bitmap IDs use different orders.
// DisplayRandomEvent maps each event to a loaded image below.
enum {
    brokenAxle = 17, brokenTongue, brokenWheel, lostOx = 23,
    lostTrail = 25, wrongTrail = 31, wagonFire
};

enum { landmarkTitleControl = 8000 };

// Read the two rectangles from one RT_LANDMARK_DISPLAY record.
// The bitmap and the title string come from the support DLL.
// Only the title needs a window of its own. Leave it hidden until
// Display draws the associated picture and shows the control.

#if __BORLANDC__ >= 0x500
// Only the later compiler needs the instance handle kept on the stack.
#pragma option -r-
#endif
LandmarkDisplay::LandmarkDisplay(HINSTANCE hInstance, HWND hWnd, unsigned int resID)
{
    signed char text[100];
    int resFail = 0;
    HGLOBAL hGlobal = 0;
    LandmarkDisplayRes *lndMrkRes;

    // A resource number occupies the offset word of a null selector.
    if (!resID)
        resFail = 1;
    else if ((hGlobal = LoadResource(hInstance,
             FindResource(hInstance, (LPCSTR)resID,
                          RT_LANDMARK_DISPLAY))) == 0)
        resFail = 1;
    if (resFail) {
        MessageBox(hWnd, OT_TEXT_LOAD_RESOURCE,
                   "LandmarkDisplay constructor", MB_OK);
        PostQuitMessage(0);
        return;
    }

    lndMrkRes = (LandmarkDisplayRes *)LockResource(hGlobal);

    dibRect.left = lndMrkRes->dibX;
    dibRect.top = lndMrkRes->dibY;
#if __BORLANDC__ >= 0x500
    dibRect.right = dibRect.left + lndMrkRes->dibWidth;
    dibRect.bottom = dibRect.top + lndMrkRes->dibHeight;
#else
    dibRect.right = lndMrkRes->dibX + lndMrkRes->dibWidth;
    dibRect.bottom = lndMrkRes->dibY + lndMrkRes->dibHeight;
#endif

    titleRect.left = lndMrkRes->titleX;
    titleRect.top = lndMrkRes->titleY;
    titleRect.right = lndMrkRes->titleX + lndMrkRes->titleWidth;
    titleRect.bottom = lndMrkRes->titleY + lndMrkRes->titleHeight;

    // DIBObj keeps the bitmap's position as well as its dimensions.
    landmarkDIB = new DIBObj(hInstance, 0);
    landmarkDIB->LoadDIB(Main::hSuppInst,
                         lndMrkRes->dibResID,
                         lndMrkRes->dibX, lndMrkRes->dibY,
                         lndMrkRes->dibWidth, lndMrkRes->dibHeight);

    // Center the caption in the second rectangle.
    LoadString(Main::hSuppInst, lndMrkRes->titleResID, text, sizeof text - 1);
    hLandmarkTitle = CreateWindow("STATIC", text,
                                  WS_CHILD | SS_CENTER,
                                  titleRect.left,
                                  titleRect.top,
                                  Width(titleRect),
                                  Height(titleRect),
                                  hWnd, landmarkTitleControl, hInstance, 0);
    GlobalUnlock(hGlobal);
    FreeResource(hGlobal);
}
#if __BORLANDC__ >= 0x500
#pragma option -r
#endif

// The parent dialog owns the title control. Windows destroys it
// when the parent closes. The bitmap is a separate allocation,
// so the display object releases it here even if the title has
// never been shown.

LandmarkDisplay::~LandmarkDisplay()
{
    if (landmarkDIB)
        delete landmarkDIB;
}

// Draw the bitmap into the caller's device context and bring the
// title back if Hide removed it. Repainting the bitmap does not
// require another call to ShowWindow while the title is visible.
void LandmarkDisplay::Display(HWND hDlg, HDC hDC)
{
    landmarkDIB->Display(hDC, 0, 0);
    if (!IsWindowVisible(hLandmarkTitle))
        ShowWindow(hLandmarkTitle, SW_SHOW);
}

// Only the child control needs hiding. The next scene overwrites
// the bitmap as part of the ordinary travel window repaint.

void LandmarkDisplay::Hide()
{
    ShowWindow(hLandmarkTitle, SW_HIDE);
}

// The landmark gives a wave filename. The CD edition uses it directly.
// The other edition keeps the stem and substitutes the MIDI extension.
// Start each MIDI tune at the beginning, even on a return visit.
void LandmarkDisplay::PlayTune(HWND hDlg)
{
    signed char text[20];

#if __BORLANDC__ >= 0x500
    // An early return avoids the later compiler's 386 near conditional jump.
    if (!Main::musicOn)
        return;
    {
#else
    if (Main::musicOn) {
#endif
        if (Main::cdROMversion) {
            StopMidi();
            LoadString(Main::hSuppInst, Route::landmark->GetWaveNameID(), text, sizeof text - 1);
            OpenMCI(hDlg, text);
            PlayMCI();
        } else {
            CloseMidi();
            LoadString(Main::hSuppInst, Route::landmark->GetWaveNameID(), text, sizeof text - 1);
            text[strlen(text) - 4] = 0;
            strcat(text, ".mid");
            OpenMidi(hDlg, text);
            PlayMidi(0);
        }
    }
}

// Load a new bitmap into the existing rectangle. A refresh keeps the
// current caption. When the party moves on to a different landmark,
// hide the title before changing its text so the next Display shows
// the new caption alongside the new picture.
// Return the bitmap load result even when only the scenery changed.
int LandmarkDisplay::Set(unsigned int dibResID, unsigned int strResID, int refresh)
{
    signed char text[100];

    LoadString(Main::hSuppInst, strResID, text, sizeof text - 1);
    if (!refresh) {
        ShowWindow(hLandmarkTitle, SW_HIDE);
        SetWindowText(hLandmarkTitle, text);
    }
    return landmarkDIB->LoadDIB(Main::hSuppInst, dibResID, 0, 0, 0, 0);
}

// The map has a fixed background and one path for each combination
// of the two cutoffs. The selected path points into one of the four
// locked arrays. No copy of that array is needed to redraw the map.
//
// A full repaint resets the last drawn point and traces the route
// from the beginning. Later calls to Update can extend the line
// without redrawing the background.

void MapClass::Display(HWND hDlg, HDC hDC, int mileMarker)
{
    if (mapDIB)
        mapDIB->Display(hDC, 0, 0);
    curPoint = 0;
    Update(hDlg, mileMarker);
}

// Each pair of points describes a segment of the red route line.
// Skip destinations with either coordinate zero. Keep the original
// test even though it also excludes points on the top or left edge.

void MapClass::DrawPathPoint(HDC hDC, int curPoint, int nextPoint)
{
    if (playerPath[nextPoint].x && playerPath[nextPoint].y) {
        MoveTo(hDC, playerPath[curPoint].x, playerPath[curPoint].y);
        LineTo(hDC, playerPath[nextPoint].x, playerPath[nextPoint].y);
    }
}

// Load the background and four possible routes. The constructor
// releases the descriptor but keeps every path locked for SetPath.

MapClass::MapClass(HINSTANCE hInstance, unsigned int resID)
{
    int resFail = 0;
    HGLOBAL hGlobal = 0;

    MapRes *mapRes;

    // A zero ID means there is no descriptor to load.
    if (!resID)
        resFail = 1;
    else if ((hGlobal = LoadResource(hInstance,
             FindResource(hInstance, (LPCSTR)resID,
                          RT_MAP_COMPOSITE))) == 0)
        resFail = 1;
    if (resFail) {
        PostQuitMessage(0);
        return;
    }

    mapRes = (MapRes *)LockResource(hGlobal);

    rect.left = mapRes->x;
    rect.top = mapRes->y;
    rect.right = mapRes->x + mapRes->width;
    rect.bottom = mapRes->y + mapRes->height;

    // The background bitmap is optional.
    if (mapRes->dibResID) {
        mapDIB = new DIBObj(hInstance, 0);
        mapDIB->LoadDIB(hInstance, mapRes->dibResID,
                        mapRes->x, mapRes->y,
                        mapRes->width, mapRes->height);
    }

    // Each missing resource leaves its own path pointer null.
    if ((hPath1 = LoadResource(hInstance,
          FindResource(hInstance, (LPCSTR)mapRes->path1ResID,
                       RT_MAP_POLYLINE))) == 0)
        path1 = 0;
    else
        path1 = (POINT *)LockResource(hPath1);

    if ((hPath2 = LoadResource(hInstance,
          FindResource(hInstance, (LPCSTR)mapRes->path2ResID,
                       RT_MAP_POLYLINE))) == 0)
        path2 = 0;
    else
        path2 = (POINT *)LockResource(hPath2);

    if ((hPath3 = LoadResource(hInstance,
          FindResource(hInstance, (LPCSTR)mapRes->path3ResID,
                       RT_MAP_POLYLINE))) == 0)
        path3 = 0;
    else
        path3 = (POINT *)LockResource(hPath3);

    if ((hPath4 = LoadResource(hInstance,
          FindResource(hInstance, (LPCSTR)mapRes->path4ResID,
                       RT_MAP_POLYLINE))) == 0)
        path4 = 0;
    else
        path4 = (POINT *)LockResource(hPath4);

    // Start with the full route, then account for the trip history.
    curPath = 1;
    curPoint = 0;
    SetPath();

    // Draw the traveled portion in red, two pixels wide.
    hRedPen = CreatePen(PS_SOLID, 2, RGB(255, 0, 0));

    FreeResource(hGlobal);
}

// Release each locked path, then the drawing objects.
// playerPath points into one of the four paths and needs no separate release.
MapClass::~MapClass()
{
    int retval;

    retval = GlobalUnlock(hPath1);
    retval = FreeResource(hPath1);
    retval = GlobalUnlock(hPath2);
    retval = FreeResource(hPath2);
    retval = GlobalUnlock(hPath3);
    retval = FreeResource(hPath3);
    retval = GlobalUnlock(hPath4);
    retval = FreeResource(hPath4);

    if (hRedPen)
        retval = DeleteObject(hRedPen);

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

    memcpy(visited, Game::usergame->GetTripHistory(), sizeof visited);
    if (Game::usergame->GetTotalLandmarks() > 0) {
        // The first seven stops precede either choice.
        for (i = 7; i < Game::usergame->GetTotalLandmarks(); ++i) {
            if (visited[i] == fort_bridger)
                greenRiverCutoff = 0;
            else if (visited[i] == fort_walla_walla)
                theDallesCutoff = 0;
        }
    }

    if (Game::usergame->GetNextLandmark() == fort_bridger)
        greenRiverCutoff = 0;
    else if (Game::usergame->GetNextLandmark() == fort_walla_walla)
        theDallesCutoff = 0;

    // The path numbers follow the order in the map descriptor.
    if (greenRiverCutoff) {
        if (theDallesCutoff) {
            curPath = 4;
            playerPath = path4;
        } else {
            curPath = 2;
            playerPath = path2;
        }
    } else {
        if (theDallesCutoff) {
            curPath = 3;
            playerPath = path3;
        } else {
            curPath = 1;
            playerPath = path1;
        }
    }
}

enum { milesPerPoint = 10, lastPoint = 207 };

// Draw through point numPts - 1, one point per ten miles of trail.
// curPoint remembers where the last update left the red line.
void MapClass::Update(HWND hWnd, int mileMarker)
{
    int i;
    int numPts;
    HDC hDC;

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, FALSE);
    RealizePalette(hDC);
    SelectObject(hDC, hRedPen);

    numPts = mileMarker / milesPerPoint;
    if (numPts > lastPoint)
        numPts = lastPoint;

    if ((int)curPoint < numPts) {
        for (i = curPoint + 1; i < numPts; ++i)
            DrawPathPoint(hDC, i - 1u, i);

#if __BORLANDC__ >= 0x500
        curPoint = numPts - 1u;
#else
        curPoint = numPts - 1;
#endif
    }

    ReleaseDC(hWnd, hDC);
}

// The wagon stays at the same screen position. A landmark starts
// off the left edge of the view and moves toward the wagon as the
// remaining distance falls. Scale that distance to the space between
// the left edge and the wagon, leaving a small gap at the destination.
//
// The visible stretch represents this many miles of trail.
const int visible_range = 65;

// Each strip wraps independently. The nearby grass moves two pixels
// per step, while the more distant mountains move just one.

void TrottyOxClass::AnimateOx(HDC hDC, unsigned long tics)
{
    int divideBy;

    const int speed_normal = 5;

    divideBy = Game::usergame->GetMilesToday() / speed_normal;

    // Advance the five walking frames once every four ticks.
    if (tics % ox_wagon_delay == 0) {
        // Borland 3.1 takes the remainder through the incremented field.
#if __BORLANDC__ == 0x410
        (++curFrame) %= 5;
#else
        ++curFrame;
        curFrame %= 5;
#endif
    }
    oxFrames[curFrame].Display(hDC, 0, 0);

    // Below five miles per day keep the full delay between steps.
    if (divideBy > 0)
        grassDelay = ox_grass_delay / divideBy + 1;
    else
        grassDelay = ox_grass_delay;
    if (tics % grassDelay == 0) {
        dibGrass.Display(hDC, curGrassOffset, 0);
        curGrassOffset -= 2;
        if (curGrassOffset < 0)
            curGrassOffset = grassWidth - 2;
    }

    // Move the distant strip less often and in smaller steps.

    if (divideBy > 0)
        mountainDelay = ox_mountain_delay / divideBy + 1;
    else
        mountainDelay = ox_mountain_delay;
    if (tics % mountainDelay == 0) {
        dibMountains.Display(hDC, curMountainOffset, 0);
        if (--curMountainOffset < 0)
            curMountainOffset = mountainsWidth - 1;
    }
}

// A complete repaint starts with the palette and the two solid
// background regions. The scrolling strips go on top. DisplayOx
// draws the foreground according to the current state of travel.

void TrottyOxClass::Display(HDC hDC,
                            unsigned long tics, unsigned long travelTics,
                            int travelTicsPerDay,
                            int timeOfDay, int event)
{
    HBRUSH hBrush;

    // Select the game palette before creating either brush.
    // Both brushes may refer to reserved palette entries.
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    UpdateColors(timeOfDay);

    // Release each brush as soon as its region is filled.
    hBrush = GetSkyBrush(hDC);
    FillRgn(hDC, hSkyRgn, hBrush);
    DeleteObject(hBrush);
    hBrush = GetGroundBrush(hDC);
    FillRgn(hDC, hGroundRgn, hBrush);
    DeleteObject(hBrush);

    // Draw the distant strip before the foreground grass.
    dibMountains.Display(hDC, curMountainOffset, 0);
    dibGrass.Display(hDC, curGrassOffset, 0);

    // Include the landmark even while an event has stopped the wagon.
    DisplayOx(hDC, tics, travelTics, travelTicsPerDay, timeOfDay, event);
}

// A landmark entering from the left needs clipping. Once the full
// image is visible, repaint the strip of ground it leaves behind.

void TrottyOxClass::DisplayLandmark(HDC hDC, unsigned long tics, int travelTicsPerDay)
{
    HBRUSH hGroundBrush;

    // The tick count locates the landmark within the current day.
    UpdateLandmark(tics, travelTicsPerDay);

    if (landmarkLoc > rect.left) {
        // The left edge of the picture has moved inside the view.
        dibLandmark.x = landmarkLoc;
        dibLandmark.Display(hDC, 0, 0);
        hGroundBrush = GetGroundBrush(hDC);
        tagRECT fillRect = dibLandmark.rect;
        fillRect.left = rect.left;
        fillRect.right = landmarkLoc;
        FillRect(hDC, &fillRect, hGroundBrush);
        DeleteObject(hGroundBrush);
    } else if (landmarkLoc + dibLandmark.width > rect.left) {
        // Temporarily narrow the draw to the visible columns.
        dibLandmark.x = rect.left;
        int dibWidth = dibLandmark.width;
        dibLandmark.width = landmarkLoc + dibLandmark.width -
                            rect.left;
        dibLandmark.Display(hDC, dibWidth - dibLandmark.width, 0);
        dibLandmark.width = dibWidth;
    }
}

// Events and wagon problems keep the landmark at the start of the day.
// Only the walking animation advances the landmark toward the wagon.
// BC5 otherwise combines the two identical DisplayLandmark calls.

void TrottyOxClass::DisplayOx(HDC hDC, unsigned long tics, unsigned long travelTics,
                              int travelTicsPerDay, int timeOfDay, int event)
{

    // A positive event number overrides the other display choices.
    if (event > 0) {
        // DisplayRandomEvent reads the current event to choose the frame.
        DisplayRandomEvent(hDC, event);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
#if __BORLANDC__ >= 0x500
        goto update_colors;
#endif
    } else if (Game::usergame->GetWagonCondition() || Game::usergame->GetOxen() <= 0) {
        // A party with no oxen must stop even when the wagon is sound.
        DisplayWagonCondition(hDC);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
#if __BORLANDC__ >= 0x500
        goto update_colors;
#endif
    } else if (travelTics < travelTicsPerDay) {
        // Use elapsed travel time while the party is on the move.
        AnimateOx(hDC, tics);
        DisplayLandmark(hDC, travelTics, travelTicsPerDay);
    } else {
        // The day is over. Show the camp image.
        oxCamp.Display(hDC, 0, 0);
        DisplayLandmark(hDC, 0, travelTicsPerDay);
    }

    // Animate the palette even when the scene itself is stationary.
    // The fixed-color path needs no palette updates.
#if __BORLANDC__ >= 0x500
update_colors:
#endif
    if (DisplayMode::video_256)
        UpdateColors(timeOfDay);

    // Display calls UpdateColors twice in palette mode, once before
    // painting the background and once here. A call to DisplayOx
    // alone advances the fade by one step.
    //
    // This distinction matters at sunset. Even when the wagon stays
    // still, a full repaint can darken the sky if the wagon is in
    // good condition.
}

// The event argument selects this display path. The current event
// record supplies the actual event ID used to choose a picture.
// Lost Trail and Wrong Trail erase the wagon by repainting the ground.
void TrottyOxClass::DisplayRandomEvent(HDC hDC, int event)
{
    HBRUSH hBrush;

    switch (Events::currentevent.eventID) {
    case wagonFire:
        oxEvents[4].Display(hDC, 0, 0);
        break;
    case brokenWheel:
        oxEvents[1].Display(hDC, 0, 0);
        break;
    case brokenTongue:
        oxEvents[2].Display(hDC, 0, 0);
        break;
    case brokenAxle:
        oxEvents[0].Display(hDC, 0, 0);
        break;
    case lostOx:
        oxEvents[3].Display(hDC, 0, 0);
        break;
    case lostTrail:
    case wrongTrail:
        hBrush = GetGroundBrush(hDC);
        FillRgn(hDC, hGroundRgn, hBrush);
        DeleteObject(hBrush);
        break;
    default:
        if (Game::usergame->GetOxen() <= 0)
            oxEvents[3].Display(hDC, 0, 0);
        else
            oxFrames[curFrame].Display(hDC, 0, 0);
        break;
    }
}

// Disable optimization here to keep a separate Display call for each condition.
#pragma option -Od
// Resting and waiting take priority over the damage indicators.
void TrottyOxClass::DisplayWagonCondition(HDC hDC)
{
    if ((Game::usergame->GetWagonCondition() & resting) ||
        (Game::usergame->GetWagonCondition() & waiting))
    {
        oxCamp.Display(hDC, 0, 0);
    } else if (Game::usergame->GetOxen() <= 0) {
        oxEvents[3].Display(hDC, 0, 0);
    } else if (Game::usergame->GetWagonCondition() & needwheel) {
        oxEvents[1].Display(hDC, 0, 0);
    } else if (Game::usergame->GetWagonCondition() & needtongue) {
        oxEvents[2].Display(hDC, 0, 0);
    } else if (Game::usergame->GetWagonCondition() & needaxle) {
        oxEvents[0].Display(hDC, 0, 0);
    } else if (Game::usergame->GetWagonCondition() & delayed) {
        // A delay without damage has no separate image.
    }

}
#pragma option -O- -k

// The caller owns the returned brush. Repaint exposed ground with
// the same color used for the original background region.
HBRUSH TrottyOxClass::GetGroundBrush(HDC hDC)
{
    HBRUSH hBrush;

    // MainWindow::InitPalette reserves two neighboring entries.
    // Display fills the ground with clr_ground, then DisplayLandmark
    // uses the same entry to erase the old image as the wagon moves.
    // A lost-trail event can also call this method to clear the view.
    //
    // On a 256-color display the brush refers to entry 227. Its RGB
    // value can change after the region has been filled. UpdateColors
    // chooses the entry from the simulation's accumulated weather.
    //
    //     Any snow on the ground       cr_snow
    //     Rain above 20, no snow       cr_green_grass
    //     All other conditions         cr_brown_grass
    //
    // Snow takes precedence even when the rain total also exceeds 20.
    //
    // The fixed-color path below skips those tests. It always requests
    // the nearest available green, regardless of the current weather.

    if (DisplayMode::video_256)
        hBrush = CreateSolidBrush(PALETTEINDEX(clr_ground));
    else
        hBrush = CreateSolidBrush(GetNearestColor(hDC, cr_green_grass));

    // The brush can be deleted as soon as FillRgn or FillRect returns.
    return hBrush;

}

// The sky fills a separate region behind the mountains. UpdateColors
// can animate its palette entry without redrawing the visible strip.

HBRUSH TrottyOxClass::GetSkyBrush(HDC hDC)
{
    HBRUSH hBrush;

    // Entry 226 is reserved for the sky. The daylight value is
    // cr_blue_sky up to partly cloudy and cr_gray_sky otherwise.
    // UpdateColors also reads the previous value from this entry to
    // compute the next step of the sunset and night transitions.
    //
    // The brush refers to the same index throughout the transition.
    // A new brush for a repaint must therefore select that index even
    // when the sky is almost black.
    //
    // Without a changeable palette there is no fade. The nearest blue
    // is used for the sky in clear and cloudy weather alike.

    // A fixed display uses an RGB value instead of a palette index.
    if (DisplayMode::video_256)
        hBrush = CreateSolidBrush(PALETTEINDEX(clr_sky));
    else
        hBrush = CreateSolidBrush(GetNearestColor(hDC, cr_blue_sky));

    // The caller releases this brush after painting the sky region.
    return hBrush;

}

enum {
    wagonCamp = 15122, wagonWheel, wagonTongue, wagonAxle, wagonFireImage, wagonNoOx
};
TrottyOxClass::TrottyOxClass(HINSTANCE hInstance, HWND hWnd, unsigned int resID)
{
    int resFailed = 0;
    HGLOBAL hGlobal = 0;

    TrottyOxRes *oxRes;
#if __BORLANDC__ >= 0x500
    // BC5 needs the loop counter declared here to keep its stack slot.
    int i;
#endif

    // The viewport descriptor supplies the five walking frames.
    if (!resID)
        resFailed = 1;
    else if ((hGlobal = LoadResource(hInstance,
             FindResource(hInstance, (LPCSTR)resID,
                          RT_TRAVEL_VIEWPORT))) == 0)
        resFailed = 1;

    if (resFailed) {
        MessageBox(hWnd, OT_TEXT_LOAD_RESOURCE,
                   "TrottyOxClass constructor", MB_OK);
        PostQuitMessage(0);
        return;
    }

    oxRes = (TrottyOxRes *)LockResource(hGlobal);

    // The travel window excludes this rectangle when repainting.
    rect.left = oxRes->x;
    rect.top = oxRes->y;
    rect.right = oxRes->x + oxRes->width;
    rect.bottom = oxRes->y + oxRes->height;

    // Both colored regions span the full width of the viewport.
    hSkyRgn = CreateRectRgn(rect.left, oxRes->skyTop, rect.right,
                            oxRes->skyTop + oxRes->skyHeight);
    hGroundRgn = CreateRectRgn(rect.left, oxRes->groundTop, rect.right,
                               oxRes->groundTop + oxRes->groundHeight);

    // Retain the full source width when clipping the scrolling strip.
    if (oxRes->mountainsRes) {
        mountainsWidth = oxRes->mountainsDIBWidth;
        curMountainOffset = oxRes->initialMountainOffset;
        dibMountains.LoadDIB(hInstance, oxRes->mountainsRes,
                             rect.left, oxRes->mountainsTop,
                             oxRes->mountainsDIBWidth, oxRes->mountainsHeight);
    }

    dibMountains.width = oxRes->width;

    // Grass and mountains wrap at different positions.
    if (oxRes->grassRes) {
        grassWidth = oxRes->grassDIBWidth;
        curGrassOffset = oxRes->initialGrassOffset;
        grassY = oxRes->grassTop;
        grassHeight = oxRes->grassHeight;
        dibGrass.LoadDIB(hInstance, oxRes->grassRes,
                         rect.left, oxRes->grassTop,
                         oxRes->grassDIBWidth, oxRes->grassHeight);
        dibGrass.width = oxRes->width;
    }

    // Every wagon and event image occupies the same rectangle.
    oxX = oxRes->oxX;
    oxY = oxRes->oxY;
    oxWidth = oxRes->oxWidth;
    oxHeight = oxRes->oxHeight;
#if __BORLANDC__ >= 0x500
    for (i = 0; i < 5; i++)
#else
    for (int i = 0; i < 5; i++)
#endif
        oxFrames[i].LoadDIB(hInstance, oxRes->frameRes[i],
                            oxX, oxY, oxWidth, oxHeight);

    curFrame = 0;
    oxCamp.LoadDIB(hInstance, wagonCamp, oxX, oxY, oxWidth, oxHeight);
    oxEvents[0].LoadDIB(hInstance, wagonAxle,
                        oxX, oxY, oxWidth, oxHeight);
    oxEvents[1].LoadDIB(hInstance, wagonWheel,
                        oxX, oxY, oxWidth, oxHeight);
    oxEvents[2].LoadDIB(hInstance, wagonTongue,
                        oxX, oxY, oxWidth, oxHeight);
    oxEvents[3].LoadDIB(hInstance, wagonNoOx,
                        oxX, oxY, oxWidth, oxHeight);
    oxEvents[4].LoadDIB(hInstance, wagonFireImage,
                        oxX, oxY, oxWidth, oxHeight);

    // Some views already have a landmark when the dialog opens.
    if (oxRes->landmarkResID) {
        int pixelDistance, finalLoc;
        dibLandmark.LoadRes(Main::hSuppInst, oxRes->landmarkResID);

        pixelsPerMile = (Width(rect) -
                         (Width(oxFrames[0].rect) + ox_wagon_space)) /
                        visible_range;
        pixelDistance = Game::usergame->MilesToNextLandmark() * pixelsPerMile;
        finalLoc = oxX - ox_wagon_space;
        if (pixelDistance > 0) {
            landmarkLoc = finalLoc - pixelDistance - dibLandmark.width;
        }
        else {
            landmarkLoc = finalLoc - dibLandmark.width;
        }
    }

    // Each bitmap now has its own handle. Release the descriptor.
    GlobalUnlock(hGlobal);
    FreeResource(hGlobal);
}

// The bitmap members release their own resources. The two regions
// were created separately and must be removed here.

TrottyOxClass::~TrottyOxClass()
{
    int retval;

    if (hSkyRgn)
        retval = DeleteObject(hSkyRgn);
    if (hGroundRgn) { }  // Both paths reach DeleteObject on the CD.
    retval = DeleteObject(hGroundRgn);

}

// A zero resource ID keeps the existing landmark picture. Recompute
// its initial position from the distance to the next stop either way.

void TrottyOxClass::SetLandmark(unsigned int hInstance, unsigned int dibResID)
{
    int pixelDistance, finalLoc;

    if (dibResID)
        dibLandmark.LoadRes(hInstance, dibResID);

    // Reserve space for the wagon and the gap before its next stop.
    pixelsPerMile = (Width(rect) -
                     (Width(oxFrames[0].rect) + ox_wagon_space)) /
                    visible_range;
    pixelDistance = Game::usergame->MilesToNextLandmark() * pixelsPerMile;
    finalLoc = oxX - ox_wagon_space;
    if (pixelDistance > 0) {
        landmarkLoc = finalLoc - pixelDistance - dibLandmark.width;
    }
    else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }
}

// Estimate the miles left within a travel day. Limit each step so a
// sudden change in the mileage estimate cannot move the image back
// or make it jump across the screen.
void TrottyOxClass::UpdateLandmark(unsigned long tics, int travelTicsPerDay)
{
    int estMilesToLandmark;
    int pixelDistance;
    int oldLoc;
    int finalLoc;

    // Keep the previous coordinate for the final bounds checks.
    oldLoc = landmarkLoc;

    // Subtract the portion of the daily mileage already covered.
    estMilesToLandmark = Game::usergame->MilesToNextLandmark() -
        Game::usergame->GetMilesToday() * tics /
        travelTicsPerDay;

    // The drawable distance excludes the width of the wagon and
    // the gap between the wagon and the landmark at arrival.
    pixelsPerMile = (Width(rect) - (Width(oxFrames[0].rect) + ox_wagon_space)) /
                    visible_range;
    pixelDistance = estMilesToLandmark * pixelsPerMile;
    finalLoc = oxX - ox_wagon_space;
    if (pixelDistance > 0) {
        landmarkLoc = finalLoc - pixelDistance - dibLandmark.width;
    }
    else {
        landmarkLoc = finalLoc - dibLandmark.width;
    }

    // Hold position if the new estimate would move the landmark back.
    if (landmarkLoc < oldLoc)
        landmarkLoc = oldLoc;
    // Limit forward movement to four pixels per update.
    if (landmarkLoc > oldLoc + 4)
        landmarkLoc = oldLoc + 4;

}

// Fade the sky toward black at sunset, then back to blue or gray.
// Only a wagon in good condition follows the sunset and night
// transitions. Otherwise the sky uses the ordinary daylight colors.

void TrottyOxClass::UpdateColors(int timeOfDay)
{
    // The 256-color display can animate a filled region by changing
    // the palette entry selected by its brush. The ground and
    // the sky each have their own reserved entry.
    //
    // Other display modes use the closest available fixed colors.
    // GetGroundBrush and GetSkyBrush choose them during painting.
    if (!DisplayMode::video_256)
        return;

    int fadeInc;
    PALETTEENTRY *palEntry;
    COLORREF color;

    fadeInc = 64 / Main::simSpeed;

    // Snow takes priority even when the rain total exceeds 20.
    if (Game::usergame->GetAccumsnow() > 0)
    {
        color = cr_snow;
    } else if (Game::usergame->GetAccumrain() > 20)
    {
        color = cr_green_grass;
    } else
    {
        color = cr_brown_grass;
    }
    palEntry = (PALETTEENTRY *)&color;
    palEntry->peFlags = PC_RESERVED;

    // The fourth COLORREF byte now holds the palette entry flags.
    AnimatePalette(Main::hPal, clr_ground, 1, palEntry);

    // A clear sunset keeps the blue component high while red and
    // green fall. A gray sky darkens evenly across all three.
    if (timeOfDay == sunset && Game::usergame->GetWagonCondition() == wagonOK) {
        // Read back the previous step before changing any channels.
        GetPaletteEntries(Main::hPal, clr_sky, 1, (PALETTEENTRY *)&color);
        palEntry = (PALETTEENTRY *)&color;
        if (Game::usergame->GetWeather() <= partlycloudy) {
            // In a clear sky, leave blue until the other channels fade.
            if (palEntry->peRed > fadeInc)
                palEntry->peRed -= fadeInc;
            else
                palEntry->peRed = 0;
            if (palEntry->peGreen > fadeInc)
                palEntry->peGreen -= fadeInc;
            else
                palEntry->peGreen = 0;
            if (palEntry->peRed < fadeInc &&
                palEntry->peGreen < fadeInc)
                if (palEntry->peBlue > fadeInc)
                    palEntry->peBlue -= fadeInc;
                else
                    palEntry->peBlue = 0;
        } else {
            // In a cloudy sky all three channels fade at half speed.
            if (palEntry->peRed > (fadeInc / 2))
                palEntry->peRed -= fadeInc / 2;
            else
                palEntry->peRed = 0;
            if (palEntry->peGreen > (fadeInc / 2))
                palEntry->peGreen -= fadeInc / 2;
            else
                palEntry->peGreen = 0;
            if (palEntry->peBlue > (fadeInc / 2))
                palEntry->peBlue -= fadeInc / 2;
            else
                palEntry->peBlue = 0;
        }
    } else if (timeOfDay == night && Game::usergame->GetWagonCondition() == wagonOK) {
        // At night the colors begin returning to the daytime values.
        GetPaletteEntries(Main::hPal, clr_sky, 1, (PALETTEENTRY *)&color);
        palEntry = (PALETTEENTRY *)&color;
        if (Game::usergame->GetWeather() <= partlycloudy) {
            // Restore blue first, then raise red and green together.
            if (palEntry->peBlue != 250) {
                if (palEntry->peBlue < 250 - fadeInc * 2)
                    palEntry->peBlue += fadeInc * 2;
                else
                    palEntry->peBlue = 250;
            } else {
                if (palEntry->peRed < 99 - fadeInc * 2)
                    palEntry->peRed += fadeInc * 2;
                else
                    palEntry->peRed = 99;
                if (palEntry->peGreen < 215 - fadeInc * 2)
                    palEntry->peGreen += fadeInc * 2;
                else
                    palEntry->peGreen = 215;
            }

        } else {
            // An overcast sky moves back toward equal RGB components.
            if (palEntry->peRed < 200)
                palEntry->peRed += fadeInc;
            else
                palEntry->peRed = 200;
            if (palEntry->peGreen < 200)
                palEntry->peGreen += fadeInc;
            else
                palEntry->peGreen = 200;
            if (palEntry->peBlue < 200)
                palEntry->peBlue += fadeInc;
            else
                palEntry->peBlue = 200;
        }
    } else {
        // Daylight and wagon problems bypass the gradual transition.
        if (Game::usergame->GetWeather() <= partlycloudy)
        {
            color = cr_blue_sky;
        } else
        {
            color = cr_gray_sky;
        }
        palEntry = (PALETTEENTRY *)&color;
    }
    palEntry->peFlags = PC_RESERVED;

    // Commit the new value to the reserved sky entry.
    AnimatePalette(Main::hPal, clr_sky, 1, palEntry);

    // Example for the default simulation speed of 4 (fadeInc = 16).
    // These are successive values of the sky entry, in RGB order.
    //
    //                          Daylight      First sunset step
    //     Clear sky           99 215 250       83 199 250
    //     Gray sky           200 200 200      192 192 192
    //
    // For clear weather the first blue decrement happens on step 13.
    // Red has reached zero and green falls from 23 to 7. Both are
    // then below 16, so blue falls from 250 to 234 on that same call.
    //
    // The return from black follows a different sequence. Blue rises
    // by 32 per call until it reaches 250. Only subsequent calls
    // increase red and green, capped at 99 and 215 respectively.
    //
    // Gray can overshoot its target for one frame. The test precedes
    // the addition, so 192 becomes 208, then 200 on the next call.

}

// TRVBOX.CPP, lines 986-1034. This method returns without drawing.
// The wagon and the conditions panel draw weather independently.

void TrottyOxClass::WeatherMask(HDC hDC, unsigned int bmpRes)
{

    return;

    // Weather rendering in the Windows 3.1 release
    //
    // The return at 18:1d0f jumps straight to the epilogue at 18:1d11.
    // Neither argument is read. The original source between the return
    // and closing brace is unknown. These notes describe the artwork
    // used by UpdateColors and DisplayWeather.
    //
    // In the wagon view, the weather colors are part of the scenery.
    // DIBObj::LoadDIB maps each byte to the same logical palette index.
    // On a 256-color display, UpdateColors can therefore recolor pixels
    // in the pictures along with the solid regions behind them.
    //
    // Sky (226) and ground (227) pixel counts per image in the Win16 EXE.
    // Use the dimensions in viewport 4007 and skip row and sector padding.
    //
    //     Picture              RCDATA     Size      Sky   Ground
    //     Mountains             15150    637 x 14   4453    122
    //     Grass                 15151    787 x  6      0   2711
    //     Walking frames  15102-15106     67 x 25      0   542-555
    //     Camp                  15122     67 x 25      0    659
    //     Wagon events    15123-15127     67 x 25      0   526-923
    //
    // The conditions panel has its own artwork. TravelClass loads
    // descriptor 4250 for the 32 x 32 rectangle at (405, 75), then
    // DisplayWeather uses the weather code to select an image and
    // caption. None of these images uses either animated color.
    //
    //     Code   Caption          String   RCDATA
    //       0    Clear              112     15601
    //       1    Partly Cloudy      113     15602
    //       2    Cloudy             114     15603
    //       3    Rainy              115     15604
    //       4    Very Rainy         116     15605
    //       5    Snowy              117     15606
    //       6    Very Snowy         118     15607
    //       7    Thunderstorm       119     15608
    //       8    Blizzard           120     15609
    //       9    Hail               121     15610
    //      10    Dust Storm         122     15611
    //      11    Fog                123     15612
    //
    // Dust Storm and Fog have identical pixels on the CD. Their
    // captions distinguish them even when the picture stays the same.
}
