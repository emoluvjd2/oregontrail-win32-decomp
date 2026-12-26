#ifndef GENUS_H
#define GENUS_H

#include "gxfile.h"

/* Genus uses far Pascal linkage. The prefixes identify the toolkit.
   gx handles the display, memory and files, gr handles drawing and
   input, tx draws text, fx handles effects and pcx reads pictures.
   The 1992 developer kits and the calls in the game identify the
   interfaces below. The game uses the large memory model. */

/* The suffix is the BIOS mode in hexadecimal. The number passed to
   Genus is its index into a table of display modes. Modes 12h and
   101h are both 640 by 480. Mode 13h also describes the byte-per-pixel
   images used by the hunting game, even on a 16-color display. */
enum { gxVGA_12 = 7, gxVGA_13 = 8, gxVESA_101 = 37 };
enum { gxTEXT = 0, gxGRAPHICS = 1 };
enum { chipVESA = 7 };

#define gxFALSE 0
#define gxTRUE  1

/* Palette kinds for gxSetConvertPalette. */
enum { gxPAL4 = 4, gxPAL5 = 5 };   /* 16 and 256 VGA colors, respectively. */

/* The VESA BIOS fills a controller information block and returns
   pointers to its mode list and manufacturer string. */
struct VesaInfo {
    char signature[4];
    unsigned version;
    char *manufacturer;
    unsigned char capabilities[4];
    unsigned *modes;
    unsigned memoryBlocks;       /* Units of 64 KB. */
    unsigned char reserved[236];
};

int far pascal gxVESAInstalled(struct VesaInfo *info);
int far pascal gxSetChipset(int chipset);
int far pascal gxVerifyDisplayType(int mode);
int far pascal gxSetDisplay(int display);
int far pascal gxSetMode(int graphics);
int far pascal gxSetConvertPalette(int type, void *palette);
int far pascal gxSetDisplayPalette(void *palette);

/* Low resolution keeps the BIOS tick rate (about 55 ms per tick).
   Genus times a delay loop over 18 ticks for shorter animation delays. */
#define gxLOWRES 0
int far pascal gxBeginTimer(int resolution);
long far pascal gxGetTime(void);
long far pascal gxElapsedTime(long start);
int far pascal gxKeyCheck(int enabled);
int far pascal gxDelay(long milliseconds);

struct PcxHeader {
    unsigned char manufacturer, version, encoding, bitsPerPixel;
    unsigned left, top, right, bottom;
    unsigned horizontalDpi, verticalDpi;
    unsigned char palette[16][3];
    unsigned char reserved, planes;
    unsigned bytesPerLine, paletteType;
    unsigned screenWidth, screenHeight;
    unsigned char padding[54];
};

/* GX keeps the pixels and palette outside the image header. The
   hunting renderer accesses pixels directly in conventional memory.
   The bounds describe the image, while the resolution describes the
   display mode. Each scan line in a plane starts on a word boundary. */
struct GXImage {
    unsigned signature;
    unsigned char minorVersion, majorVersion;
    int mode;
    unsigned left, top, right, bottom;
    unsigned displayWidth, displayHeight;
    unsigned char planes, bitsPerPixel;
    unsigned stride, memoryType;     /* Stride includes the alignment byte. */
    unsigned char *pixels;
    unsigned paletteType;
    unsigned char *palette;
    /* GX maps 16 KB pages into up to four slots for banked images. */
    unsigned memoryHandle, pageCount, nextPage;
    unsigned firstSlot, slotCount;
    unsigned width, height;
    unsigned rowBytes;           /* Bytes in one plane before stride padding. */
    unsigned char edgeMask, inverseEdgeMask; /* Last byte of a partial row. */
    unsigned planeRows;          /* Height times the number of planes. */
    unsigned char privateData[74];
};

/* Lib functions read named entries in the game's GXL archive.
   Virtual targets an offscreen image, Display writes to a video page. */
int far pascal pcxGetLibPalette(int mode, struct Archive *archive, char *name, void *palette);
int far pascal pcxGetLibHeader(struct Archive *archive, char *name,
                              struct PcxHeader *header);
int far pascal pcxLibVirtual(struct Archive *archive, char *name,
                             struct GXImage *image, int x, int y);
int far pascal pcxLibDisplay(struct Archive *archive, char *name, int x, int y, int page);

/* A font combines the text settings with an image of the characters.
   Subtract firstChar from a character code to index the two tables.
   The public TX header leaves the storage after maxWidth to the library. */
struct Font {
    unsigned signature, type;
    unsigned firstChar, lastChar, height;
    unsigned sheetWidth, ascent, descent;
    unsigned alignment, ink, paper, direction, face, operation;
    unsigned underline;
    /* A nonzero fixedSpacing takes the place of individual character
       widths when the fixed-width style is on. Otherwise the library
       adds letterSpacing after each character except the last. */
    unsigned fixedSpacing, letterSpacing, maxWidth;
    struct GXImage image;
    unsigned *offsets, *widths;
};

/* The GX Graphics event record (GREVENT). The mask says what happened.
   State describes the keys and buttons held when the event was queued. */
struct Input {
    int mask;
    char ascii, scan;
    int state;          /* Low byte holds BIOS shift flags, high byte mouse buttons. */
    int curx, cury;     /* Cursor position in pixels. */
    long stime;         /* BIOS timer ticks since midnight. */
};

/* The grE flags select which events go into the queue. L and R
   identify the left and right mouse buttons. Most screens accept
   keystrokes and clicks. A drag also needs movement and releases. */
enum {
    grENOEVENTS = 0, grEMOUSEMOVE = 1,
    grELPRESS = 2, grELRELEASE = 4, grERPRESS = 8, grERRELEASE = 16,
    grEALLMOUSE = 0x001f, grEKEYBOARD = 0x8000,
    PRESS_EVENTS = grEKEYBOARD | grELPRESS | grERPRESS
};
/* The mouse driver numbers the buttons in the low three bits. Genus
   stores those bits one byte higher in the event's state word. */
enum { grLBUTTON = 1, grRBUTTON = 2, grMBUTTON = 4 };
enum { MOUSE_BUTTONS = (grLBUTTON | grRBUTTON | grMBUTTON) << 8 };

/* Tracking reports motion even when the cursor is hidden for drawing. */
#define grHIDE gxFALSE
#define grSHOW gxTRUE
#define grTRACK gxTRUE

/* Standard arrow, wait cursor and the slot for a custom cursor. */
enum { grCARROW = 0, grCTIME = 8, grCUSER = 9 };
int far pascal grInitMouse(void);
int far pascal grStopMouse(void);
int far pascal grTrackMouse(int enabled);
int far pascal grDisplayMouse(int visible);
int far pascal grSetMouseStyle(int shape, int color);
int far pascal grSetMouseMask(int number, int x, int y, int *image, int *mask);
int far pascal grGetMousePos(int *x, int *y);
int far pascal grGetMouseButtons(void);
int far pascal grSetEventMask(int mask);
int far pascal grClearEvents(void);
int far pascal grGetEvent(struct Input *input);
int far pascal grGetEventStatus(int *pending, int *lost);
int far pascal grWaitEvent(struct Input *input);

/* The scale divisor is 32767, so even the upper limit can be returned. */
int far pascal gxGetRandom(int limit);
int far pascal gxSetRandom(int seed);

/* gxSET copies pixels. gxXOR combines them with the destination so
   drawing the same shape twice restores the previous pixels. */
enum { gxSET = 0, gxXOR = 3 };

/* The drawing library keeps the current pen and fill settings.
   Rectangles include both corners and can have a fill and an outline.
   Solid lines and solid fills use different pattern numbers. */
enum { grOUTLINE = 1, grFILL = 2 };
enum { grLSOLID = 0xffff, grFSOLID = 0 };
#define grOPAQUE gxFALSE
int far pascal grSetActiveVirtual(struct GXImage *image);
int far pascal grSetVirtual(int enabled);
int far pascal grSetOp(int mode);
int far pascal grGetColor(void);
int far pascal grSetColor(int color);
int far pascal grSetFillStyle(int pattern, int color, int transparent);
int far pascal grSetLineStyle(int pattern, int thickness);
int far pascal grDrawCircle(int x, int y, int radius, int style);
int far pascal grDrawLine(int left, int top, int right, int bottom);
int far pascal grDrawRect(int left, int top, int right, int bottom, int style);

/* Genus calls an offscreen image a virtual screen. Its pixels can live
   in conventional memory (CMM) or extended memory (XMM). */
enum { gxCMM = 0, gxXMM = 3 };
int far pascal gxSetUserMalloc(void *pascal (*allocate)(unsigned long),
                               int pascal (*release)(void *),
                               unsigned long pascal (*available)(void));
long far pascal gxVirtualFree(int memoryType);
int far pascal gxRemoveXMM(void);
int far pascal gxGetDisplay(void);
int far pascal gxCreateVirtual(int memoryType, struct GXImage *image,
                               int mode, int width, int height);
int far pascal gxClearVirtual(struct GXImage *image, int color);
int far pascal gxDestroyVirtual(struct GXImage *image);
int far pascal gxPutImage(struct GXImage *image, int operation, int x, int y, int page);
int far pascal gxGetImage(struct GXImage *image, int left, int top,
                          int right, int bottom, int page);

/* VirtualDisplay copies to the visible screen. VirtualVirtual copies
   between two offscreen images. */
int far pascal gxVirtualDisplay(struct GXImage *image, int sourceX, int sourceY,
                              int left, int top, int right, int bottom, int page);
int far pascal gxVirtualVirtual(struct GXImage *source, int left, int top,
                                int right, int bottom, struct GXImage *destination,
                                int x, int y, int mode);

/* The effects library skips pixels of the key color. In 16 colors
   it makes a separate mask. In 256 colors the two headers refer to
   the same pixels. The last word tells FX when to skip freeing them.
   PutImage draws on a screen page and ImageVirtual into another image. */
struct FXImage {
    unsigned signature;
    int keyColor;
    struct GXImage *source;
    struct GXImage mask;
    unsigned char privateData[6];
};

int far pascal fxSetDelay(long delay);
int far pascal fxSetKeyColor(int color);
int far pascal fxCreateImage(struct FXImage *sprite, struct GXImage *image, int memoryType);
int far pascal fxDestroyImage(struct FXImage *sprite);
int far pascal fxPutImage(struct FXImage *sprite, int x, int y, int page);
int far pascal fxImageVirtual(struct FXImage *sprite, struct GXImage *image, int x, int y);

/* txSetAlign takes the horizontal anchor first, then the vertical
   anchor. A value of 2 centers the text on x in the first argument.
   In the second it places the font's baseline at y. */
enum { txLEFT = 1, txCENTER = 2, txRIGHT = 4 };
enum { txBASE = 2, txTOP = 8 };
enum { txTXT8X16 = 6 };     /* BIOS 8 by 16 character generator. */
int far pascal txChrHeight(void);
int far pascal txStrWidth(char *text);
int far pascal txFreeFont(struct Font *font);
int far pascal txRomFont(int memoryType, int which, struct Font *font);
int far pascal txSetFont(struct Font *font);
int far pascal txLibFont(int memoryType, struct Archive *archive, char *name,
                         struct Font *font);
int far pascal txSetColor(int ink, int paper);
int far pascal txSetAlign(int horizontal, int vertical);
int far pascal txPutString(char *text, int x, int y);
int far pascal txGetViewPort(int *left, int *top, int *right, int *bottom);
int far pascal txSetViewPort(int left, int top, int right, int bottom);
/* For wrapped text, x and y mark the top left of the first line.
   Genus restores the font's previous alignment when it returns. */
int far pascal txWrapString(char *text, int *x, int *y);

#endif
