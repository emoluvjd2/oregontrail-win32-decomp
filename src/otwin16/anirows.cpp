// ANIMATE.CPP. Bottom-up, 8-bit DIBs with rows padded to four bytes.
#include "animate.h"
#if __BORLANDC__ == 0x410
// The later DOS header supplies the Windows selector increment.
#include <segdefs.h>
#include <segdos.h>
#else
#include <dos.h>
#endif

// ANIMATE.CPP assigns individual source lines to saves, pixel operations
// and restores in the three loops below. The C++ versions in the BC5
// branches draw the same ordinary rows with different instructions.
// See docs/recovery/win95-sprite-loops-2026-12-14.md for the evidence.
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
#if __BORLANDC__ == 0x410
    if (back_x + (int)(back_w - 1) >= (int)background.width)
        back_w = background.width - back_x;
    if (back_y + (int)(back_h - 1) >= (int)background.height)
        back_h = background.height - back_y;
#else
    if (back_x + ((int)back_w - 1) >= (int)background.width)
        back_w = background.width - back_x;
    if (back_y + ((int)back_h - 1) >= (int)background.height)
        back_h = background.height - back_y;
#endif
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

    unsigned int ahincr = __SegIncr;

    // Count visible pixels separately from the padded output stride.
    unsigned int offwidth = back_w;
    signed char huge *src = background.GetImagePtr();
    unsigned long h = (unsigned long)(background.height - back_y - back_h)
                    * bwidth
                    + back_x;
    // Skip the rest of the background row after each copy.
    unsigned int rast_add = bwidth - offwidth;

#if __BORLANDC__ == 0x410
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
#else
    src += h;
    unsigned int selector = SELECTOROF(src), offset = OFFSETOF(src);
    signed char far *dest = (signed char far *)offscreen;
    unsigned int row = 0;
    for (;;) {
        for (unsigned int col = 0; col < offwidth; ++col) {
            dest[row + col] = *(signed char far *)MAKELP(selector, offset);
            if (++offset == 0)
                selector += ahincr;
        }
        if (row == last_raster)
            break;
        row += owidth;
        if (OFFSETOF(dest) + row > last_raster)
            break;
        offset += rast_add;
        if (offset < rast_add)
            selector += ahincr;
    }
#endif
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
#if __BORLANDC__ == 0x410
    // dw and dh count the pixels that survive clipping.
    unsigned int dw, dh;
    unsigned int h;
    int dx, dy;
    unsigned int owidth;
    int col;
#else
    int dw, dh;
    unsigned int h;
    int dx, dy;
    unsigned int owidth, col, offwidth, offheight;
    int x1, y1;
    signed char far *b;
    unsigned int bits_width, end;
#endif

    // Both the frame sheet and the destination must be locked.
    if (!bits || !offscreen)
        return;

    if (ani.back_x >= (int)background.width || ani.back_y >= (int)background.height ||
        ani.back_x + (int)ani.back_w - 1 < 0 || ani.back_y + (int)ani.back_h - 1 < 0)
        return;

#if __BORLANDC__ == 0x410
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
#else
    offwidth = ani.back_w;
    offheight = ani.back_h;
    x1 = ani.back_x;
    y1 = ani.back_y;
    if (x + ((int)width - 1) < x1 || x1 + ((int)offwidth - 1) < x)
        return;
    if (y + ((int)height - 1) < y1 || y1 + ((int)offheight - 1) < y)
        return;
#endif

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

#if __BORLANDC__ == 0x410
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
#else
    if (dw <= 0 || dh <= 0)
        return;

    // The offscreen buffer and the sheet of frames each fit in one segment.
    b = (signed char far *)bits;
    bits_width = (width * total_frames) % 4 == 0 ? width * total_frames :
        width * total_frames - (width * total_frames) % 4 + 4;
    // Start on the top visible scanline of each bottom-up DIB.
    // col indexes the destination and h indexes the frame sheet.
    col = (offheight - 1 - dy) * owidth + dx;
    end = (offheight - dy - dh) * owidth;
    h = (y <= y1 ? height - 1 - (y1 - y) : height - 1) * bits_width +
        current_frame * width;

    // Direction 1 mirrors the whole frame before clipping. Other nonzero
    // values reverse just the visible pixels.
    if (direction == 1) {
        h += width - dw;
        if (x < x1)
            h -= x1 - x;
    } else if (x <= x1)
        h += x1 - x;
    if (direction)
        h += dw - 1;

    unsigned char tc = transparent_color;
    signed char far *dest = (signed char far *)offscreen;
    for (;;) {
        for (int i = 0; i < dw; ++i) {
            signed char pixel = b[direction ? h - i : h + i];
            if ((unsigned char)pixel != tc)
                dest[col + i] = pixel;
        }
        // The Win16 blitter stops if either new offset has its sign bit set.
        h -= bits_width;
        col -= owidth;
        unsigned int source_offset = OFFSETOF(b) + h;
        unsigned int dest_offset = OFFSETOF(dest) + col;
        if ((int)source_offset < 0 || (int)dest_offset < 0 || dest_offset < end)
            break;
    }
#endif
}
#pragma option -r -2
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
