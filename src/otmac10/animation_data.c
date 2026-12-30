#include "application.h"

/* Image decompression. The sample width selects the row. Row zero is unused. */
short fieldMask[8] = { 0, 1, 3, 7, 15, 31, 63, 127 };
short bytesPerGroup[8] = { 0, 1, 1, 3, 1, 5, 3, 7 };
short fieldsPerGroup[8] = { 0, 8, 4, 8, 2, 8, 4, 8 };
short fieldByte[8][8] = {
    { 0 },
    { 0 },
    { 0 },
    { 0, 0, 0, 1, 1, 1, 2, 2 },
    { 0 },
    { 0, 0, 1, 1, 2, 3, 3, 4 },
    { 0, 0, 1, 2 },
    { 0, 0, 1, 2, 3, 4, 5, 6 }
};
short fieldShift[8][8] = {
    { 0 },
    { 0, 1, 2, 3, 4, 5, 6, 7 },
    { 0, 2, 4, 6 },
    { 0, 3, 6, 1, 4, 7, 2, 5 },
    { 0, 4 },
    { 0, 5, 2, 7, 4, 1, 6, 3 },
    { 0, 6, 4, 2 },
    { 0, 7, 6, 5, 4, 3, 2, 1 }
};

/* A scanline can reuse an earlier palette. Save its location in the
   packed image and expand only the current palette into paletteIndex. */
unsigned char paletteCount;
unsigned char paletteIndex[256];
unsigned char *paletteRows[350];

/* Wagon and landmark animation between stops. */
short trailMiles;
long trailTicks;
long trailFrameCount;
SpriteState *trailLandmark;
ColorSpec trailColors[8];
unsigned char trailPace;
unsigned long nextTrailStep;
Animator trailAnimator;
ImageListHandle trailImages;
SpriteFrame *trailFrames;
long lastTrailTick;
long lastLandmarkX;
