#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "sprite_blitter_runtime.h"

typedef char AnimationObjectSizeCheck[sizeof(AnimationObject) == 0x38 ? 1 : -1];

#pragma optimize("s", off)
#pragma optimize("t", on)

// ANIMATE.CPP, line 120. The scene owns the sprite's source pixels.
AnimationObject::~AnimationObject()
{
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
    }
}

// ANIMATE.CPP, lines 515-536.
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

#pragma optimize("", on)
