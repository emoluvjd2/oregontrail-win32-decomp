#ifndef ANIM_H
#define ANIM_H

#include "genus.h"

/* Each animation occupies one row of a shared frame sheet. */
struct Animation {
    struct GXImage *image;
    long lastDraw, interval;
    int frame, lastFrame;
    int x, y, height, width;
    int number, sourceY, active;
};

/* The river crossing and raft sheets use these palette entries for
   transparent pixels. The hunting pictures have their own colors. */
enum { RIVER_KEY_256 = 23, RIVER_KEY_16 = 2 };

/* Moving sprites keep separate image and transparency records for each
   frame, plus a copy of the screen under their previous position. */
struct Sprite {
    struct FXImage **sprites;
    struct GXImage **images;
    struct GXImage *background;
    long lastDraw, interval;
    long lastMove, moveInterval;
    int frame, lastFrame;
    int x, y, height, width;
    int oldX, oldY;
    int number, sourceY, active, layer;
};

int CyclePalette(long *start, int interval, int first, int last, int direction);
int DrawFrame(struct Animation *item);
int DrawSprites(struct Sprite **items, int number, int count);
int LoadSprites(char *name, struct Sprite **items);
int FreeSprites(struct Sprite **items, int count);
int LoadAnimations(char *name, struct Animation **items, struct GXImage *image);
int FreeAnimations(struct Animation **items, int count);

#endif
