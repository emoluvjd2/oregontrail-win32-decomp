#ifndef HUNT_H
#define HUNT_H

#include "genus.h"

enum { LEFT = 2, RIGHT = 1 };

struct HuntItem {
    struct GXImage *image;
    int x, y, height, width;
    int frame, lastFrame;
    long interval, lastDraw;
    int step, kind, direction, animal, layer;
    /* Bullet paths use y = intercept + slope * x / SHOT_SCALE. */
    long intercept, slope;
    int targetX, targetY;
};

int Hunt(int *bullets, int month, int weather, int snow, long lastHunt,
         long distance, int region, int seconds);

#ifdef CD
void CopyHunt256(struct GXImage *image, struct HuntItem *item,
                 int x, int y, int height, int width, int transparent);
void CopyHunt16(struct GXImage *image, struct HuntItem *item,
                int x, int y, int height, int width, int transparent);
#endif

#endif
