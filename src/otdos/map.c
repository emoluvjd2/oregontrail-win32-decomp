/* Map and side view of the wagon on the trail. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "game.h"
#include "genus.h"
#include "screen.h"
#include "otalloc.h"
#include "anim.h"

enum { MAP_LEFT = 116, MAP_RIGHT = 377 };
enum { LANDMARK_WIDTH = 118, LANDMARK_HEIGHT = 30, APPROACH_MILES = 63 };

int DrawRoute(long distance, int route);
int LandmarkMileage(int route, int landmark);
int ShowBreakdown(struct Game *game);

int DrawMap(struct Game *game, struct Animation **wagon,
            struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
            struct GXImage *landmarks, int *row, int *landmarkX);
void DrawLandscape(struct Game *game, struct Animation **wagon,
                   struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
                   struct GXImage *landmarks, int *row, int *landmarkX);

/* The first stop has no traveled route to trace. */
int DrawMap(struct Game *game, struct Animation **wagon,
            struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
            struct GXImage *landmarks, int *row, int *landmarkX)
{
    struct GXImage *map;

    grDisplayMouse(grHIDE);
    LoadImage(&map, "MAP.PCC");
    gxPutImage(map, 0, MAP_LEFT, 114, gxSET);
    gxDestroyVirtual(map);
    FreeMemory(map);
    DrawLandscape(game, wagon, hills, hillX, trail, trailX,
                  landmarks, row, landmarkX);
    if (game->landmark > 0)
        DrawRoute(game->distance, game->route);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Most stops have numbered pictures. The four crossings share one. */
int ShowLandmark(int landmark)
{
    char number[4];
    struct GXImage *image;
    char name[20] = "LAND";
    char river[] = "RIVERX.PCC";
    char *captions[] = { OT_LANDMARK_NAMES };

    txSetFont(fonts[2]);
    if (landmark != KANSAS_RIVER && landmark != BIG_BLUE_RIVER &&
        landmark != GREEN_RIVER && landmark != SNAKE_RIVER) {
        itoa(landmark, number, 10);
        strcat(name, number);
        strcat(name, ".PCC");
    } else
        strcpy(name, river);
    LoadImage(&image, name);

    grDisplayMouse(grHIDE);
    gxPutImage(image, 0, MAP_LEFT, 32, gxSET);
    grSetColor(colors[BLACK]);
    grDrawLine(MAP_LEFT, 187, MAP_RIGHT, 187);
    grDrawLine(MAP_LEFT, 189, MAP_RIGHT, 189);
    grSetColor(colors[RED]);
    grDrawLine(MAP_LEFT, 188, MAP_RIGHT, 188);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(MAP_LEFT, 190, MAP_RIGHT, 232, grFILL);
    txSetAlign(txCENTER, txTOP);
    txSetColor(colors[BLACK], colors[BROWN]);
    txPutString(captions[landmark], 246, 205);
    grDisplayMouse(grSHOW);
    gxDestroyVirtual(image);
    FreeMemory(image);
    return 0;
}

void DrawLandscape(struct Game *game, struct Animation **wagon,
                   struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
                   struct GXImage *landmarks, int *row, int *landmarkX)
{
    /* The 256-color scene uses different sky and ground palette entries. */
    if (screenDepth == 8)
        grSetFillStyle(grFSOLID, 228, grOPAQUE);
    else
        grSetFillStyle(grFSOLID, 12, grOPAQUE);
    grDrawRect(MAP_LEFT, 32, MAP_RIGHT, 74, grFILL);
    if (screenDepth == 8)
        grSetFillStyle(grFSOLID, 168, grOPAQUE);
    else
        grSetFillStyle(grFSOLID, 10, grOPAQUE);
    grDrawRect(MAP_LEFT, 75, MAP_RIGHT, 110, grFILL);
    grSetColor(colors[BLACK]);
    grDrawLine(MAP_LEFT, 111, MAP_RIGHT, 111);
    grDrawLine(MAP_LEFT, 113, MAP_RIGHT, 113);
    grSetColor(colors[RED]);
    grDrawLine(MAP_LEFT, 112, MAP_RIGHT, 112);
    gxVirtualDisplay(hills, hillX, 0, MAP_LEFT, 61, MAP_RIGHT, 74, gxSET);
    gxVirtualDisplay(trail, trailX, 0, MAP_LEFT, 105, MAP_RIGHT, 110, gxSET);

    /* On arrival place the landmark beside the wagon. While approaching,
       clip the picture if it starts left of the visible map. */
    if (game->landmark > 0) {
        if (LandmarkMileage(game->route, game->landmark) == game->distance) {
            gxVirtualDisplay(landmarks, 0, row[game->landmark] * LANDMARK_HEIGHT,
                           wagon[0]->x - 120, 75, wagon[0]->x - 3, 104, gxSET);
            *landmarkX = wagon[0]->x - 120;
        } else if (LandmarkMileage(game->route, game->landmark) - APPROACH_MILES <= game->distance) {
            if (*landmarkX < MAP_LEFT) {
                gxVirtualDisplay(landmarks, MAP_LEFT - *landmarkX - 1,
                               row[game->landmark] * LANDMARK_HEIGHT,
                               MAP_LEFT, 75,
                               LANDMARK_WIDTH - 1 - (MAP_LEFT - *landmarkX) + MAP_LEFT,
                               104, gxSET);
            } else
                gxVirtualDisplay(landmarks, 0, row[game->landmark] * LANDMARK_HEIGHT,
                               *landmarkX, 75, *landmarkX + LANDMARK_WIDTH - 1, 104,
                               gxSET);
        }
    }
    if (!game->brokenPart && game->oxen) {
        wagon[0]->frame = 0;
        DrawFrame(wagon[0]);
    } else
        ShowBreakdown(game);
}
