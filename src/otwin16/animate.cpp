// Clip and redraw moving sprites against a paletted background.

#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "animate.h"

// KERNEL exports the selector step and shift as offsets. Read the
// offset of each imported symbol without dereferencing the pointer.
// The scanline copy adds __AHINCR when the source offset wraps.
// Borland uses __AHSHIFT when indexing a huge pointer.

extern LPWORD PASCAL __AHINCR, PASCAL __AHSHIFT;

// Each Image holds a palette index table and a handle to the pixels.
// The pixel data comes from a resource in the supplied module. Some
// callers use only the position and size, passing zero for ResID.

// Allocate the header even when the image has no resource.
Image::Image(HINSTANCE hInstance, unsigned int w, unsigned int h, unsigned int ResID)
{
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
        hbits = LoadResource(hInstance, FindResource(hInstance, (LPCSTR)ResID, RT_RCDATA));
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
AnimationObject::AnimationObject()
{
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

// ANIMATE.CPP. Bottom-up, 8-bit DIBs with rows padded to four bytes.

// A row that spans two segments must continue at offset zero of the next.

// ANIMATE.CPP assigns individual source lines to saves, pixel operations
// and restores in the three loops below. The earlier C++ trials drew
// the same ordinary rows with different instructions.
// The sprite audit checks every instruction against its own source line.
//
// ClearOffscreen copies clean background pixels into a temporary DIB.
// Erasing the old frame and preparing the new one take a single pass.
// The background can exceed 64 KiB. The small offscreen rectangle
// fits in a single segment and has its own four-byte scanline pitch.
//
// Clip before calculating the source offset or the final output row.
void AnimationObject::ClearOffscreen(Image &background, signed char huge *offscreen)
{

    if (!offscreen)
        return;

    // bwidth is the source stride in bytes, including row padding.
    unsigned int bwidth = background.width % 4 == 0 ? background.width : background.width - background.width % 4 + 4;

    // The bounding rectangle covers both positions.
    back_x = x <= old_x ? x : old_x;
    back_y = y <= old_y ? y : old_y;
    back_w = x <= old_x ? width + (old_x - x) : width + (x - old_x);
    back_h = y <= old_y ? height + (old_y - y) : height + (y - old_y);

    if (back_x >= (int)background.width || back_y >= (int)background.height ||
        back_x + (int)back_w - 1 < 0 || back_y + (int)back_h - 1 < 0) {
        back_w = 0; back_h = 0;
        return;
    }
    if (back_x + (int)(back_w - 1) >= (int)background.width)
        back_w = background.width - back_x;
    if (back_y + (int)(back_h - 1) >= (int)background.height)
        back_h = background.height - back_y;
    if (back_x < 0) {
        back_w += back_x;
        back_x = 0;
    }
    if (back_y < 0) {
        back_h += back_y;
        back_y = 0;
    }

    if ((int)back_w <= 0 || (int)back_h <= 0)
        return;

    unsigned int owidth = back_w % 4 == 0 ? back_w : back_w - back_w % 4 + 4;
    unsigned int last_raster = (back_h - 1) * owidth;

    if (!background.GetImagePtr())
        return;

    unsigned int ahincr = OFFSETOF(&__AHINCR);

    // Count visible pixels separately from the padded output stride.
    unsigned int offwidth = back_w;
    signed char huge *src = background.GetImagePtr();
    unsigned long h = (unsigned long)(background.height - back_y - back_h)
                    * bwidth
                    + back_x;
    // Skip the rest of the background row after each copy.
    unsigned int rast_add = bwidth - offwidth;

    src = src + h;
    // DS:SI reads the background. ES:DI writes the buffer. DX counts pixels.
    asm {
        push ds
        push si
        push di
        push es
        // A carry from SI needs a 64 KiB selector step (ahincr).
        lds si, src
        les di, offscreen
        xor dx, dx
    }
copy_pixel:
    asm {
        mov al, [si]
        mov es:[di], al
        inc dx
        inc di
        add si, 1
        jnc next_pixel
        mov ax, ds
        add ax, ahincr
        mov ds, ax
    }
next_pixel:
    asm {
        cmp dx, offwidth
        jb copy_pixel
        sub di, dx

        // The row skip can cross a selector boundary too.
        add si, rast_add
        jnc next_row
        mov ax, ds
        add ax, ahincr
        mov ds, ax
    }
next_row:
    asm {
        xor dx, dx
        add di, owidth
        cmp di, last_raster
        jbe copy_pixel

        pop es
        pop di
        pop si
        pop ds
    }
}

// ClearOffscreen left a clean rectangle around the sprite that moved.
// The caller redraws each sprite intersecting that rectangle in depth
// order. Here ani owns the rectangle and this object supplies a frame.
//
// The sheet holds total_frames images side by side. Source and
// destination scanlines both run from left to right in memory, with
// the bottom scanline first. The upper left pixel of the visible piece
// lies near the end of each buffer.
//
// For a normal frame, SI and DI both advance across the row. For a
// mirrored frame, SI moves backwards from the other end of the source
// row. Both paths leave transparent pixels alone so earlier layers
// show through.
//
// The buffers must each fit in one segment. Only ClearOffscreen has
// to advance a selector when the offset wraps.
void AnimationObject::CopyObject(AnimationObject &ani, signed char huge *offscreen,
                                 Image &background)
{
    // dw and dh count the pixels that survive clipping.
    unsigned int dw, dh;
    unsigned int h;
    int dx, dy;
    unsigned int owidth;
    int col;

    // Both the frame sheet and the destination must be locked.
    if (!bits || !offscreen)
        return;

    if (ani.back_x >= (int)background.width || ani.back_y >= (int)background.height ||
        ani.back_x + (int)ani.back_w - 1 < 0 || ani.back_y + (int)ani.back_h - 1 < 0)
        return;

    unsigned int offwidth = ani.back_w;
    unsigned int offheight = ani.back_h;

    int x1, y1;
    x1 = ani.back_x;
    y1 = ani.back_y;

    // Reject disjoint rectangles before subtracting unsigned widths.
    if (x + (int)(width - 1) < x1 || x1 + (int)(offwidth - 1) < x)
        return;
    if (y + (int)(height - 1) < y1 || y1 + (int)(offheight - 1) < y)
        return;

    // dx and dy locate the intersection in the buffer. dw and dh measure it.
    owidth = offwidth % 4 == 0 ? offwidth : offwidth - offwidth % 4 + 4;

    dx = x <= x1 ? 0 : x - x1;
    dy = y <= y1 ? 0 : y - y1;
    if (x < x1) {
        dw = width - (x1 - x);
        if (dw > offwidth)
            dw = offwidth;
    }
    else if (dx + width > offwidth)
        dw = offwidth - dx;
    else
        dw = width;

    if (y < y1) {
        dh = height - (y1 - y);
        if (dh > offheight)
            dh = offheight;
    }
    else if (dy + height > offheight)
        dh = offheight - dy;
    else
        dh = height;

    // The whole sheet fits in one segment. Each scanline contains
    // every frame, with padding only at the end.
    signed char huge *b = bits;
    unsigned int bits_width = (width * total_frames) % 4 == 0 ?
        width * total_frames :
        width * total_frames - (width * total_frames) % 4 + 4;

    // col is the first destination offset. end marks its lowest row.
    col = y <= y1 ? (offheight - 1) * owidth : (offheight - 1 - (y - y1)) * owidth;
    col += dx;
    int end = y <= y1 ? (offheight - 1 - (dh - 1)) * owidth :
        (offheight - 1 - (dy + (dh - 1))) * owidth;

    // h indexes the byte just before the visible part of the frame.
    h = y <= y1 ? (height - 1 - (y1 - y)) * bits_width + current_frame * width - 1 :
        (height - 1) * bits_width + current_frame * width - 1;

    if (direction == 1) {
        h = h + (width - dw);
        if (x < x1)
            h = h - (x1 - x);
    }
    else if (x <= x1)
        h = h + (x1 - x);

    unsigned char tc = (unsigned char)transparent_color;
    unsigned int end_w = dw;

    if (!direction) {
        // SI starts just before the visible source. DI points at the first output pixel.
        asm {
            push ds
            push si
            push di
            push es
            // DS:SI reads pixels and ES:DI writes the destination.
            lds si, b
            les di, offscreen
            add si, h
            inc si
            add di, col
            xor dx, dx
        }
    forwardPixel:
        asm {
            mov al, [si]
            cmp al, tc
            je skipForward
            mov es:[di], al
        }
    skipForward:
        asm {
            inc dx
            inc di
            inc si
            cmp dx, end_w
            jb forwardPixel
            sub di, dx
            sub si, dx
            xor dx, dx
            sub si, bits_width
            js finishRows
            sub di, owidth
            js finishRows
            cmp di, end
            jae forwardPixel
        }
        // Stop if either next-row offset has its high bit set.

    } else {
        // Start at the last visible source pixel and read right to left.
        asm {
            push ds
            push si
            push di
            push es

            lds si, b
            les di, offscreen
            add si, h
            add di, col
            add si, end_w
            xor dx, dx
        }
    mirrorPixel:
        asm {
            mov al, [si]
            cmp al, tc
            je skipMirror
            mov es:[di], al
        }
    skipMirror:
        asm {
            inc dx
            inc di
            dec si
            cmp dx, end_w
            jb mirrorPixel
            sub di, dx
            xor dx, dx
            add si, end_w
            sub si, bits_width
            js finishRows
            sub di, owidth
            js finishRows
            cmp di, end
            jb finishRows
            jmp mirrorPixel
        }
    }
finishRows:
    // Both directions leave the same four saved words on the stack.
    asm {
        pop es
        pop di
        pop si
        pop ds
    }
}

int AnimationObject::GetPixel(int x_pos, int y_pos)
{
    // Sample one frame at the requested position.
    if (!bits)
        return -1;

    if (x_pos >= width || x_pos < 0 || y_pos >= height || y_pos < 0)
        return -1;

    int pixel;

    unsigned int bits_width = (width * total_frames) % 4 == 0 ?
        width * total_frames :
        width * total_frames - (width * total_frames) % 4 + 4;

    // The original subtracts one before adding the horizontal position.
    unsigned int row = y_pos * bits_width + current_frame * width - 1;
    row = row + x_pos;

    pixel = bits[row];
    return pixel;
}
