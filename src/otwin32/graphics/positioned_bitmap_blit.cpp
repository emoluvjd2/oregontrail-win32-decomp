// OTCTRL.CPP. Draw from the current source offset and wrap at the right edge.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "positioned_bitmap_descriptor_state.h"

// beginSegWidth is the span from xOffset to the source's right edge.
// If the view extends past it, draw the balance from column zero.
int DIBObj::Display(void* hDC, int xOffset, int yOffset)
{
    void* bits;
    BITMAPINFOHEADER* info;
    int endSegWidth;
    int beginSegWidth;

    bits = dibBits;
    if (bits == 0) {
        return 0;
    }

    info = bi;
    // The destination width stays fixed while the source scrolls.
    // A single copy suffices until the right edge comes into view.
    endSegWidth = width;
    beginSegWidth = info->biWidth - xOffset;
    if (beginSegWidth < endSegWidth) {
        endSegWidth = endSegWidth - beginSegWidth;
        StretchDIBits(
            hDC,
            x,
            y,
            beginSegWidth,
            height,
            xOffset,
            yOffset,
            beginSegWidth,
            height,
            bits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
        // Continue at source column zero on the same scan lines. Place this
        // strip immediately to the right of the first one.
        StretchDIBits(
            hDC,
            x + beginSegWidth,
            y,
            endSegWidth,
            height,
            0,
            yOffset,
            endSegWidth,
            height,
            dibBits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
    } else {
        StretchDIBits(
            hDC,
            x,
            y,
            endSegWidth,
            height,
            xOffset,
            yOffset,
            endSegWidth,
            height,
            bits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
    }

    return 1;
}
