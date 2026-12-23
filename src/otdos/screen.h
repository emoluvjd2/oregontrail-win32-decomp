#ifndef SCREEN_H
#define SCREEN_H

#include <conio.h>
#include "genus.h"

/* Startup chooses the graphics archive, image storage and color depth.
   The dialog and journal code use the same logical palette in both modes. */
extern int screenDepth;
extern int imageMemory;
extern struct Archive archive;
extern struct Font *fonts[];
extern char palette256[256][3], palette16[16][3];
extern int black, brown, white;
extern int colors[16];

int LoadImage(struct GXImage **image, char *name);
int ShowImage(char *name, int x, int y);

#endif
