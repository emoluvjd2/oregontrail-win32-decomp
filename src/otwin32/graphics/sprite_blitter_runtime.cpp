// Sprite initialization, palette-indexed DIB drawing, and buffer compositing.

#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "sprite_blitter_runtime.h"
#include "raw_indexed_bitmap_runtime.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "gdi32.lib")

// Favor speed over size in this module. These are VC4 settings for the
// rebuild. The original project options and source directives are unknown.
#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Reserve the bitmap header and 256 palette indices. InitFrameBits fills
// these in once the caller has set the frame dimensions.
AnimationObject::AnimationObject()
{
    current_frame = 0;
    last_time_drawn = 0;
    total_frames = 0;
    tic_delta = 0;
    x = 0;
    bits = static_cast<unsigned char*>(0);
    y = 0;
    old_x = 0;
    old_y = 0;
    width = 0;
    height = 0;
    direction = 0;
    id = 0;
    status = 0;
    endy = 0;
    depth = 0;

    enum { kColors = 256 };
    const unsigned long bytes = sizeof(BITMAPINFOHEADER) + kColors * sizeof(WORD);
    HGLOBAL memory = GlobalAlloc(GMEM_FIXED, bytes);
    hbi = memory;
    bi = static_cast<BITMAPINFO*>(GlobalLock(memory));
}

// Display the completed update rectangle at the background's screen
// origin. The next update must also erase the frame we just displayed.
void AnimationObject::DrawAnimationObject(
        void* screen_hDC,
        Image* background,
        const void* offscreen)
{
    if (offscreen && bi &&
        back_x < (int)background->width &&
        back_y < (int)background->height &&
        back_x + back_w - 1 >= 0 &&
        back_y + back_h - 1 >= 0) {
        old_x = x;
        old_y = y;
        bi->bmiHeader.biWidth = back_w;
        bi->bmiHeader.biHeight = back_h;
        bi->bmiHeader.biSizeImage = back_w * back_h;

        StretchDIBits(
            static_cast<HDC>(screen_hDC),
            background->x + back_x,
            back_y + background->y,
            back_w,
            back_h,
            0,
            0,
            back_w,
            back_h,
            offscreen,
            bi,
            DIB_PAL_COLORS,
            SRCCOPY);
    }
}

// DIB_PAL_COLORS makes each WORD in the color table a palette index.
// Map pixel values directly to the corresponding logical palette entries.
void AnimationObject::InitFrameBits()
{
    unsigned short* pal;
    int i;

    i = 0;
    if (bi != 0) {
        old_x = x;
        old_y = y;
        bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi->bmiHeader.biPlanes = 1;
        bi->bmiHeader.biBitCount = 8;
        bi->bmiHeader.biWidth = width;
        bi->bmiHeader.biHeight = height;
        bi->bmiHeader.biCompression = BI_RGB;
        bi->bmiHeader.biSizeImage = 0;
        bi->bmiHeader.biXPelsPerMeter = 0;
        bi->bmiHeader.biYPelsPerMeter = 0;
        bi->bmiHeader.biClrImportant = 0;
        bi->bmiHeader.biClrUsed = 0;
        pal =
            (unsigned short*)((char*)bi + bi->bmiHeader.biSize);
        do {
            *pal = (short)i;
            ++pal;
            ++i;
        } while (i < 0x100);
    }
}

// Each 8-bit scanline begins at a DWORD boundary.
static inline unsigned int SpriteRowStride(unsigned int width)
{
    unsigned int remainder = width & 3;
    return remainder ? width - remainder + 4 : width;
}

// The CD saves ESI and EDI again around the three pixel loops. The C++
// versions tested with VC4 copied the pixels but omitted those extra saves
// and restores. Win16 line records also separate the pixel instructions.
// See docs/recovery/win95-sprite-loops-2026-12-14.md for the comparison.

// ANIMATE.CPP, lines 219-321. Erase the previous frame and prepare the new frame.
void AnimationObject::ClearOffscreen(
    Image* background,
    unsigned char* offscreen)
{
    if (!offscreen)
        return;

    unsigned int bwidth = SpriteRowStride(background->width);

    // Include both frame positions before clipping to the background.
    back_x = min(x, old_x);
    back_y = min(y, old_y);
    back_w = x > old_x ? width - old_x + x : width - x + old_x;
    back_h = y > old_y ? height - old_y + y : height - y + old_y;

    if (back_x >= (int)background->width || back_y >= (int)background->height ||
        back_x + back_w - 1 < 0 || back_y + back_h - 1 < 0) {
        back_w = 0;
        back_h = 0;
        return;
    }
    if (back_x + back_w - 1 >= (int)background->width)
        back_w = background->width - back_x;
    if (back_y + back_h - 1 >= (int)background->height)
        back_h = background->height - back_y;
    if (back_x < 0) {
        back_w += back_x;
        back_x = 0;
    }
    if (back_y < 0) {
        back_h += back_y;
        back_y = 0;
    }
    if (!back_w || !back_h)
        return;

    // last_raster points to the start of the top row of the DIB.
    unsigned int owidth = back_w % 4 == 0 ? back_w : back_w - back_w % 4 + 4;
    unsigned char* last_raster = offscreen + (back_h - 1) * owidth;
    if (!background->bits)
        return;

    unsigned int offwidth = back_w;
    // rast_add skips the rest of the background row after the visible
    // pixels. The destination has its own padded row length, owidth.
    unsigned int rast_add = bwidth - offwidth;
    const unsigned char* src = background->bits +
        (background->height - back_y - back_h) * bwidth + back_x;

    // Both DIBs start at the bottom. Copy only the pixels of each row.
    // ESI reads the background, EDI writes the buffer, EDX counts pixels.
    __asm {
        push edi
        push esi
        mov esi, src
        mov edi, offscreen
        xor edx, edx
    copy_pixel:
        mov al, [esi]
        mov [edi], al
        inc edi
        inc esi
        inc edx
        cmp edx, offwidth
        jb copy_pixel
        // Return to the start of this output row before adding its stride.
        sub edi, edx
        add esi, rast_add
        xor edx, edx
        add edi, owidth
        cmp edi, last_raster
        jbe copy_pixel
        pop esi
        pop edi
    }
}

// ANIMATE.CPP, lines 339-513. ani and background are required, as in the
// original reference parameters. Several objects can share an update area.
void AnimationObject::CopyObject(
    AnimationObject* ani,
    unsigned char* offscreen,
    Image* background)
{
    // dw and dh are the clipped width and height. dx and dy place that
    // visible part of the sprite within the update rectangle.
    unsigned int dw, dh;
    unsigned int h;
    int dx, dy;
    unsigned int owidth, col, offwidth, offheight;
    int x1, y1;
    const unsigned char* b;
    unsigned int bits_width;
    short end;
    unsigned char* last_row;
    unsigned int count;
    unsigned char tc;

    if (!bits || !offscreen)
        return;
    if (ani->back_x >= (int)background->width || ani->back_y >= (int)background->height ||
        ani->back_x + ani->back_w - 1 < 0 || ani->back_y + ani->back_h - 1 < 0)
        return;

    offwidth = ani->back_w;
    offheight = ani->back_h;
    x1 = ani->back_x;
    y1 = ani->back_y;
    if (x + width - 1 < x1 || x1 + (int)offwidth - 1 < x)
        return;
    if (y + height - 1 < y1 || y1 + (int)offheight - 1 < y)
        return;

    // Locate the visible frame within the padded destination.
    if (offwidth % 4 == 0)
        owidth = offwidth;
    else
        owidth = offwidth - offwidth % 4 + 4;
    dx = x > x1 ? x - x1 : 0;
    dy = y > y1 ? y - y1 : 0;
    if (x < x1) {
        dw = x - x1 + width;
        if (dw > offwidth)
            dw = offwidth;
    } else if (dx + width > offwidth)
        dw = offwidth - dx;
    else
        dw = width;
    if (y < y1) {
        dh = y - y1 + height;
        if (dh > offheight)
            dh = offheight;
    } else if (dy + height > offheight)
        dh = offheight - dy;
    else
        dh = height;

    b = bits;
    if (((width * total_frames) & 3) == 0)
        bits_width = width * total_frames;
    else
        bits_width = width * total_frames - ((width * total_frames) & 3) + 4;

    // Start at the uppermost visible scanline in the bottom-up DIBs.
    if (y > y1)
        col = (offheight - 1 - (y - y1)) * owidth;
    else
        col = (offheight - 1) * owidth;
    col += dx;

    // The original stores this byte offset as a signed word. A large
    // update can wrap the offset and move the limit before the buffer.
    if (y > y1)
        end = (offheight - dy - dh) * owidth;
    else
        end = (offheight - dh) * owidth;
    last_row = offscreen + end;

    // h points one byte before the leftmost visible source pixel.
    if (y > y1)
        h = (height - 1) * bits_width + current_frame * width - 1;
    else
        h = (height - 1 - (y1 - y)) * bits_width + current_frame * width - 1;

    // Direction 1 mirrors the full frame before clipping. Other nonzero
    // directions reverse just the visible columns.
    if (direction == 1) {
        h += width - dw;
        if (x < x1)
            h -= x1 - x;
    } else if (x <= x1)
        h += x1 - x;

    // ESI walks the sheet, EDI writes the buffer, EDX counts columns.
    // Both directions share the register restores at finishRows.
    // A pixel equal to tc leaves the previous layer visible. Both pointers
    // still advance so the remaining pixels keep their positions.
    tc = (unsigned char)transparent_color;
    count = dw;
    if (!direction) {
        __asm {
            push esi
            push edi
            mov esi, b
            mov edi, offscreen
            add esi, h
            inc esi
            add edi, col
            xor edx, edx
        copyPixel:
            mov al, [esi]
            cmp al, tc
            je skipPixel
            mov [edi], al
        skipPixel:
            inc edx
            inc edi
            inc esi
            cmp edx, count
            jb copyPixel
            // Rewind the visible columns, then move down one row in each DIB.
            sub edi, edx
            sub esi, edx
            xor edx, edx
            sub esi, bits_width
            sub edi, owidth
            cmp edi, last_row
            jae copyPixel
        }
    finishRows:
        __asm {
            pop edi
            pop esi
        }
    } else {
        // Start at the rightmost visible source pixel and step left.
        __asm {
            push esi
            push edi
            mov esi, b
            mov edi, offscreen
            add esi, h
            add edi, col
            add esi, count
            xor edx, edx
        }
    mirrorPixel:
        __asm {
            mov al, [esi]
            cmp al, tc
            je skipMirrorPixel
            mov [edi], al
        skipMirrorPixel:
            inc edx
            inc edi
            dec esi
            cmp edx, count
            jb mirrorPixel
            // The source moved left, so add count to reach its starting column.
            sub edi, edx
            xor edx, edx
            add esi, count
            sub esi, bits_width
            sub edi, owidth
            cmp edi, last_row
            jb finishRows
        }
        goto mirrorPixel;
    }
}

#pragma optimize("", on)
#pragma code_seg()
