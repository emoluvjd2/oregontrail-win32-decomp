/* C comparison for sprite.asm. Build with DOS_C_COMPARE=1.
   The caller has already rejected items outside
   the area being redrawn. Both images fit in one segment apiece. */
#include "hunt.h"

enum { PLANES = 4, PIXELS_PER_BYTE = 8 };

/* Copy one byte per pixel. The CD paints columns from right to left
   here, even when the source sprite is facing right. */
void CopyHunt256(struct GXImage *image, struct HuntItem *item,
                 int x, int y, int height, int width, int transparent)
{
    int left, top, sourceX, sourceY;
    unsigned columns, rows, row;
    int column;
    unsigned sourceStride, stride;
    unsigned char *source, *dest;

    stride = image->stride;
    dest = image->pixels;
    left = x < 0 ? 0 : x;
    top = y < 0 ? 0 : y;
    columns = item->width + x;
    if (columns >= width)
        columns = width;
    columns -= left;
    if (!columns)
        return;
    rows = item->height + y;
    if (rows >= height)
        rows = height;
    rows -= top;
    if (!rows)
        return;

    sourceX = x < 0 ? -x : 0;
    sourceY = y < 0 ? -y : 0;
    if (item->direction == LEFT)
        sourceX = (item->frame + 1) * item->width - sourceX - 1;
    else
        sourceX += item->frame * item->width;
    sourceStride = item->image->stride;
    source = item->image->pixels + sourceY * sourceStride + sourceX;
    dest += top * stride + left;

    /* For a mirrored frame the source starts at its right edge.
       Walk it forwards while the destination column counts down. */
    for (row = 0; row < rows; row++) {
        column = columns - 1;
        if (item->direction == LEFT) {
            source -= column;
            do {
                if (*source != transparent)
                    dest[column] = *source;
                source++;
            } while (--column >= 0);
            source--;
        } else {
            do {
                if (source[column] != transparent)
                    dest[column] = source[column];
            } while (--column >= 0);
        }
        source += sourceStride;
        dest += stride;
    }
}

/* The caller passes a word for transparency in both modes. Here
   only its low byte is compared with the source pixel.
   The destination stores each line in four adjacent bit planes.
   The most significant bit in each byte is the leftmost pixel. */
void CopyHunt16(struct GXImage *image, struct HuntItem *item,
                int x, int y, int height, int width, int transparent)
{
    int left, top, sourceX, sourceY;
    unsigned columns, rows, row, column;
    unsigned sourceStride, stride;
    unsigned char *source, *dest, *pixel;
    unsigned char color;
    unsigned mask, index;
    int plane;

    stride = image->stride;
    dest = image->pixels;
    left = x < 0 ? 0 : x;
    top = y < 0 ? 0 : y;
    columns = item->width + x;
    if (columns >= width)
        columns = width;
    columns -= left;
    if (!columns)
        return;
    rows = item->height + y;
    if (rows >= height)
        rows = height;
    rows -= top;
    if (!rows)
        return;

    sourceX = x < 0 ? -x : 0;
    sourceY = y < 0 ? -y : 0;
    if (item->direction == LEFT)
        sourceX = (item->frame + 1) * item->width - sourceX - 1;
    else
        sourceX += item->frame * item->width;
    sourceStride = item->image->stride;
    source = item->image->pixels + sourceY * sourceStride + sourceX;
    dest += top * PLANES * stride;

    for (row = 0; row < rows; row++) {
        pixel = source;
        for (column = left; column < left + columns; column++) {
            color = *pixel;
            if (color != (unsigned char)transparent) {
                mask = 1 << (7 - (column & 7));
                index = column / PIXELS_PER_BYTE;
                /* Keep the other seven pixels in each plane. Successive
                   bits of the source color go to successive planes. */
                for (plane = 0; plane < PLANES; plane++) {
                    dest[index] &= ~mask;
                    if (color & 1)
                        dest[index] |= mask;
                    color >>= 1;
                    index += stride;
                }
            }
            if (item->direction == LEFT)
                pixel--;
            else
                pixel++;
        }
        source += sourceStride;
        dest += PLANES * stride;
    }
}
