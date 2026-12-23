// ANIMATE.CPP. Images supply the background. Animation objects hold a
// strip of sprite frames and track which part of the screen to refresh.
#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "raw_indexed_bitmap_runtime.h"
#include "sprite_blitter_runtime.h"

enum { kSpritePlanes = 1, kSpriteDepth = 8 };

// With DIB_PAL_COLORS the table after the header contains palette
// indexes. Pixel n should select entry n in the current palette.
static inline void InitPalette(BITMAPINFO* bi)
{
    WORD* pal = (WORD*)((BYTE*)bi + bi->bmiHeader.biSize);
    for (int i = 0; i < kImageColors; ++i)
        *pal++ = (WORD)i;
}

// Allocate the bitmap header even for an empty image. With a resource ID,
// copy the pixels so they stay available after the resource is released.
Image::Image(
    HINSTANCE hInstance,
    int w,
    int h,
    const void* ResID)
{
    HRSRC info;
    HGLOBAL hCopy;
    HGLOBAL hResource;
    DWORD size;
    void* pixels;

    height = h;
    width = w;
    x = 0;
    y = 0;

    hbi = 0;
    hbits = 0;
    bi = 0;
    bits = 0;

    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + kImageColors * sizeof(WORD));
    bi = (BITMAPINFO*)GlobalLock(hbi);

    if (ResID) {
        info = FindResourceA(
            hInstance,
            (LPCSTR)ResID,
            RT_RCDATA);
        hbits = LoadResource(hInstance, info);
        bits = (unsigned char*)LockResource(hbits);
        size = SizeofResource(hInstance, info);
        hCopy = GlobalAlloc(GMEM_FIXED, size);
        pixels = GlobalLock(hCopy);
        memcpy(pixels, bits, size);
        hResource = hbits;
        bits = (unsigned char*)pixels;
        FreeResource(hResource);
        hbits = hCopy;
    }
}

// Each image owns two independently locked global blocks.
// An image created without a resource can have just the header.
Image::~Image()
{
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
    }

    if (hbits) {
        GlobalUnlock(hbits);
        GlobalFree(hbits);
    }
}

// Borrow the caller's coordinates for the duration of DrawImage.
// Sprites use this same origin when they update a smaller rectangle.
struct BitmapOrigin {
    const int& x;
    const int& y;

    BitmapOrigin(const int& left, const int& top) : x(left), y(top) {}
};

static inline void DrawIndexedDib(
    Image& image,
    HDC dc,
    const BitmapOrigin& destination)
{
    int width;
    int height;
    int x;
    int y;

    height = image.height;
    width = image.width;
    y = destination.y;
    x = destination.x;
    StretchDIBits(
        dc, x, y, width, height,
        0, 0, width, height,
        image.bits, image.bi, DIB_PAL_COLORS, SRCCOPY);

    // Keep the requested position even if GDI could not draw the image.
    image.x = x;
    image.y = y;
}

// Build an 8-bit bitmap header at draw time. Each color table entry
// selects the same numbered slot in the active palette.
void Image::DrawImage(HDC screen_hDC, int x1, int y1)
{
    if (!bits || !bi)
        return;

    bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi->bmiHeader.biPlanes = kSpritePlanes;
    bi->bmiHeader.biBitCount = kSpriteDepth;
    bi->bmiHeader.biWidth = width;
    bi->bmiHeader.biHeight = height;
    bi->bmiHeader.biCompression = BI_RGB;
    bi->bmiHeader.biSizeImage = 0;
    bi->bmiHeader.biXPelsPerMeter = 0;
    bi->bmiHeader.biYPelsPerMeter = 0;
    bi->bmiHeader.biClrImportant = 0;
    bi->bmiHeader.biClrUsed = 0;
    InitPalette(bi);

    const BitmapOrigin destination(x1, y1);
    DrawIndexedDib(*this, screen_hDC, destination);
}

// Reserve the bitmap header and 256 palette indices. InitFrameBits fills
// these in once the caller has set the frame dimensions.
AnimationObject::AnimationObject()
{
    last_time_drawn = 0;
    tic_delta = 0;
    bits = 0;
    current_frame = 0;
    total_frames = 0;
    x = 0;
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

    const unsigned long bytes = sizeof(BITMAPINFOHEADER) + kImageColors * sizeof(WORD);
    HGLOBAL memory = GlobalAlloc(GMEM_FIXED, bytes);
    hbi = memory;
    bi = (BITMAPINFO*)GlobalLock(memory);
}

// Only the header belongs to this sprite. Its scene owns the pixels.
AnimationObject::~AnimationObject()
{
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
    }
}

// Display the completed update rectangle at the background's screen
// origin. The next update must also erase the frame we just displayed.
void AnimationObject::DrawAnimationObject(
    HDC screen_hDC,
    Image* background,
    const void* offscreen)
{
    if (!offscreen || !bi)
        return;

    if (back_x >= (int)background->width || back_y >= (int)background->height ||
        back_x + back_w - 1 < 0 || back_y + back_h - 1 < 0)
        return;

    old_x = x;
    old_y = y;

    // Only the clipped part of the image is in the offscreen buffer.
    bi->bmiHeader.biWidth = back_w;
    bi->bmiHeader.biHeight = back_h;
    bi->bmiHeader.biSizeImage = back_w * back_h;

    StretchDIBits(screen_hDC, back_x + background->x, back_y + background->y,
                  back_w, back_h, 0, 0, back_w, back_h,
                  offscreen, bi, DIB_PAL_COLORS, SRCCOPY);
}

// DIB_PAL_COLORS makes each WORD in the color table a palette index.
// Map pixel values directly to the corresponding logical palette entries.
void AnimationObject::InitFrameBits()
{
    if (!bi)
        return;

    old_x = x;
    old_y = y;
    bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi->bmiHeader.biPlanes = kSpritePlanes;
    bi->bmiHeader.biBitCount = kSpriteDepth;
    bi->bmiHeader.biWidth = width;
    bi->bmiHeader.biHeight = height;
    bi->bmiHeader.biCompression = BI_RGB;
    bi->bmiHeader.biSizeImage = 0;
    bi->bmiHeader.biXPelsPerMeter = 0;
    bi->bmiHeader.biYPelsPerMeter = 0;
    bi->bmiHeader.biClrImportant = 0;
    bi->bmiHeader.biClrUsed = 0;
    InitPalette(bi);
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

// Restore the background under both the old and the new frame.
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

// Several sprites can overlap the update area. The moving sprite (ani)
// supplies the rectangle. This sprite supplies the pixels to draw in it.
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
    unsigned int owidth;
    int col;

    if (!bits || !offscreen)
        return;
    if (ani->back_x >= (int)background->width || ani->back_y >= (int)background->height ||
        ani->back_x + ani->back_w - 1 < 0 || ani->back_y + ani->back_h - 1 < 0)
        return;

    unsigned int offwidth = ani->back_w;
    unsigned int offheight = ani->back_h;
    int x1, y1;
    x1 = ani->back_x;
    y1 = ani->back_y;

    // Discard disjoint rectangles before subtracting unsigned widths.
    if (x + width - 1 < x1 || x1 + (int)offwidth - 1 < x)
        return;
    if (y + height - 1 < y1 || y1 + (int)offheight - 1 < y)
        return;

    // Locate the visible frame within the padded destination.
    owidth = offwidth % 4 == 0 ? offwidth : offwidth - offwidth % 4 + 4;
    dx = x <= x1 ? 0 : x - x1;
    dy = y <= y1 ? 0 : y - y1;
    if (x < x1) {
        dw = width - (x1 - x);
        if (dw > offwidth)
            dw = offwidth;
    } else if (dx + width > offwidth)
        dw = offwidth - dx;
    else
        dw = width;
    if (y < y1) {
        dh = height - (y1 - y);
        if (dh > offheight)
            dh = offheight;
    } else if (dy + height > offheight)
        dh = offheight - dy;
    else
        dh = height;

    const unsigned char* b = bits;
    unsigned int bits_width;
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
    short end;
    if (y > y1)
        end = (offheight - dy - dh) * owidth;
    else
        end = (offheight - dh) * owidth;
    unsigned char* last_row = offscreen + end;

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
    unsigned char tc = (unsigned char)transparent_color;
    unsigned int count = dw;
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

// A frame shares each DWORD-aligned row with its neighbors. The original
// computes a 16-bit offset and interprets the palette index as signed.
short AnimationObject::GetPixel(short x_pos, short y_pos) const
{
    short x_local;
    unsigned short columns;
    short bits_width;

    if (bits == 0) {
        return -1;
    }

    const short frame_width = (short)width;
    x_local = x_pos;
    if (x_local < (unsigned short)frame_width && x_local >= 0) {
        const short y_local = y_pos;
        if (y_local < height && y_local >= 0) {
            columns = total_frames;
            if ((columns * (unsigned short)frame_width & 3) == 0) {
                bits_width = (short)(frame_width * columns);
            } else {
                bits_width = (short)((frame_width * columns - (frame_width * columns & 3)) + 4);
            }

            return (short)(signed char)bits[
                (unsigned short)(current_frame * frame_width + bits_width * y_local + x_local - 1)];
        }
    }

    return -1;
}
