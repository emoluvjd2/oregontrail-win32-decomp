#include "animate.h"
// Each Image holds a palette index table and a handle to the pixels.
// The pixel data comes from a resource in the supplied module. Some
// callers use only the position and size, passing zero for ResID.
//
// The BC5 comparison needs 286 mode for the constructor entry and
// resource type, and 386 mode for the pointer assignments. Borland
// 3.1 generates the original instructions in 386 mode throughout.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif

// Allocate the header even when the image has no resource.
Image::Image(HINSTANCE hInstance, unsigned int w, unsigned int h, unsigned int ResID)
{
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
    height = h;
    width = w;
    x = 0; y = 0;

    hbi = 0;
    hbits = 0;
    bi = 0;
    bits = 0;

    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(WORD));
    bi = (LPBITMAPINFOHEADER)GlobalLock(hbi);

    if (ResID) {
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
        hbits = LoadResource(hInstance, FindResource(hInstance, (LPCSTR)ResID, RT_RCDATA));
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
        bits = (signed char huge *)LockResource(hbits);
    }
}
Image::~Image()
{
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);  // The header and palette share one allocation.
    }
    if (hbits) {  // Position-only images have no pixel resource.
        GlobalUnlock(hbits);
        FreeResource(hbits);
    }
}

// Draw the background with the palette already selected in screen_hDC.
// Each byte in the resource indexes that palette. Windows expects the
// color table immediately after the header, with a WORD per entry when
// the caller specifies DIB_PAL_COLORS.
//
// The image keeps the screen position for subsequent animation updates.
// A sprite uses coordinates relative to this origin. A partial redraw
// adds the origin to the rectangle saved by ClearOffscreen.
//
// If either lock failed, the previous position stays in effect.
void Image::DrawImage(HDC screen_hDC, unsigned int x1, unsigned int y1)
{
    LPWORD pal;
    int i;

    // Either pointer can be null when a resource is missing.
    if (!bits || !bi)
        return;

    // A positive height describes a bottom-up uncompressed bitmap.
    bi->biSize = sizeof(tagBITMAPINFOHEADER);
    bi->biPlanes = 1;
    bi->biBitCount = 8;
    bi->biWidth = width;
    bi->biHeight = height;
    bi->biCompression = 0;
    bi->biSizeImage = 0;
    bi->biXPelsPerMeter = 0;
    bi->biYPelsPerMeter = 0;
    bi->biClrImportant = 0;
    bi->biClrUsed = 0;

    // Use all 256 entries in their original order.
    pal = (LPWORD)((char far *)bi + bi->biSize);

    for (i = 0; i < 256; ++i) {
        *pal = i;
        ++pal;
    }

    // Copy the full image without scaling.
    StretchDIBits(screen_hDC, x1, y1, width, height, 0, 0, width, height,
                  bits, (LPBITMAPINFO)bi, DIB_PAL_COLORS, SRCCOPY);
    x = x1; y = y1;
}

// A new sprite has no frame sheet or previous position.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
AnimationObject::AnimationObject()
{
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
    last_time_drawn = 0;
    tic_delta = 0;
    bits = 0;  // The caller supplies the frame sheet.
    current_frame = 0;
    total_frames = 0;
    x = 0; y = 0;
    old_x = 0; old_y = 0;
    width = 0; height = 0;
    direction = 0;
    id = 0;
    status = 0;
    endy = 0;
    depth = 0;
    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(WORD));
    bi = (LPBITMAPINFOHEADER)GlobalLock(hbi);
}
AnimationObject::~AnimationObject()
{
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
    }
}

// Transfer the changed rectangle from the offscreen buffer to the screen.
// The rectangle covers the sprite's old and new positions so the same
// transfer erases the old frame and places the new one.
//
// The buffer already contains the background and any overlapping frames.
// Its origin is the corner of the changed rectangle. Only the destination
// needs the background's screen offset.
//
// Clipping uses signed screen coordinates even though the buffer width
// and height are unsigned words.
void AnimationObject::DrawAnimationObject(HDC screen_hDC, Image &background,
                                          signed char huge *offscreen)
{

    if (!offscreen || !bi)
        return;

    if (back_x >= (int)background.width || back_y >= (int)background.height ||
        back_x + (int)back_w - 1 < 0 || back_y + (int)back_h - 1 < 0)
        return;

    old_x = x;
    old_y = y;

    // The header must describe the clipped buffer for this frame.
    bi->biWidth = back_w;
    bi->biHeight = back_h;
    bi->biSizeImage = (unsigned long)back_w * back_h;

    StretchDIBits(screen_hDC, back_x + background.x, back_y + background.y,
                  back_w, back_h,
                  0, 0, back_w, back_h, offscreen, (LPBITMAPINFO)bi, DIB_PAL_COLORS, SRCCOPY);
}

// Prepare the bitmap header used for the first frame.
//
// The first update has no previous frame to erase. Starting both pairs
// of coordinates at the same point keeps that first rectangle small.
// Later draws save the last position in DrawAnimationObject.
//
// The header describes one frame, even when the resource contains a
// whole row of frames. CopyObject handles the wider source stride.
void AnimationObject::InitFrameBits()
{
    LPWORD pal;
    int i;

    if (!bi)
        return;

    // Start with the current position as the previous one.
    old_x = x;
    old_y = y;

    // A positive height describes a bottom-up uncompressed bitmap.
    bi->biSize = sizeof(tagBITMAPINFOHEADER);
    bi->biPlanes = 1;
    bi->biBitCount = 8;
    bi->biWidth = width;
    bi->biHeight = height;
    bi->biCompression = 0;
    bi->biSizeImage = 0;
    bi->biXPelsPerMeter = 0;
    bi->biYPelsPerMeter = 0;
    bi->biClrImportant = 0;
    bi->biClrUsed = 0;

    // Use all 256 entries in their original order.
    pal = (LPWORD)((char far *)bi + bi->biSize);

    for (i = 0; i < 256; ++i) {
        *pal = i;
        ++pal;
    }
}
