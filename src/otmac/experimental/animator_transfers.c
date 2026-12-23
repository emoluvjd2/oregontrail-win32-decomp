#include <Types.h>
#include <Quickdraw.h>

#pragma segment Animator

/* The indexed-color path uses top-down rows with independent strides.
   Each transparent pixel (palette index 0) preserves the destination.
   Widths 1 through 459 have defined entries in the Mac dispatch table.
   The Mac counts down the whole 16-bit height until it reaches zero. */
pascal void MaskRows(Ptr source, Ptr dest, short srcStride, short dstStride,
                     short width, short height)
{
    unsigned short rows = height;
    short x;

    if (!width)
        return;
    while (rows--) {
        for (x = 0; x < width; ++x)
            if (source[x])
                dest[x] = source[x];
        source += srcStride;
        dest += dstStride;
    }
}

/* The two images can have different row padding. Copy only the visible
   bytes, then advance each pointer by its own stride. */
pascal void CopyRows(Ptr source, Ptr dest, short srcStride, short dstStride,
                     short width, short height)
{
    unsigned short rows = height;
    short x;

    if (!width)
        return;
    while (rows--) {
        for (x = 0; x < width; ++x)
            dest[x] = source[x];
        source += srcStride;
        dest += dstStride;
    }
}

/* A monochrome GrafPort embeds a BitMap. A color port stores a handle
   in its place. A PixMap itself has the top bit set in rowBytes. */
static BitMap *PortBits(BitMap *bits)
{
    if (((unsigned short)bits->rowBytes & 0xc000) == 0xc000)
        return (BitMap *)*(PixMapHandle)bits->baseAddr;
    return bits;
}

static short PixelDepth(BitMap *bits)
{
    return bits->rowBytes < 0 ? ((PixMapPtr)bits)->pixelSize : 1;
}

/* Clamp each edge to the clip rectangle. Disjoint boxes can leave the
   result empty or inverted. */
static void ClipBox(Rect *area, Rect *clip)
{
    if (area->left < clip->left)
        area->left = clip->left;
    if (area->right > clip->right)
        area->right = clip->right;
    if (area->top < clip->top)
        area->top = clip->top;
    if (area->bottom > clip->bottom)
        area->bottom = clip->bottom;
}

/* QuickDraw numbers the bits from the high end of each word. Both
   transfer routines start on a 16-bit boundary, then work in groups
   of 32. Their edge masks meet when the span fits one group. */
typedef struct {
    Ptr first;
    unsigned short stride;
    short groups;
    unsigned long left, right;
} RowSpan;

/* Source and destination start on word boundaries. The disc uses
   an unsigned bit position for reads and a signed one for writes. */
static Ptr StartOfRun(BitMap *map, unsigned short y, short word)
{
    unsigned short stride = map->rowBytes & 0x3fff;

    return map->baseAddr + (long)y * stride + word * 2;
}

static void PlanSpan(RowSpan *span, BitMap *map, Rect *area, short depth)
{
    short left, right;
    unsigned short width;

    left = (area->left - map->bounds.left) * depth;
    right = (area->right - map->bounds.left) * depth;
    width = right - (left & ~15);
    span->first = StartOfRun(map, area->top - map->bounds.top, left >> 4);
    span->stride = map->rowBytes & 0x3fff;
    /* Round up in a 16-bit word before counting 32-bit groups. */
    span->groups = (unsigned short)(width + 31) >> 5;
    span->left = ~0UL >> (left & 15);
    span->right = ~0UL << ((-width) & 31);
    if (span->groups == 1)
        span->left &= span->right;
}

/* Use the destination depth for both surfaces. The source rectangle
   fixes the starting point. Its far edge and the optional mask region
   do not change the copy size in this routine. */
pascal void TransferBits(BitMap *source, BitMap *dest, Rect *from, Rect *to,
                         short mode, RgnHandle mask)
{
    /* Kept in the public signature for QuickDraw callers. */
#pragma unused(mask)
    BitMap *port;
    Rect area, clip;
    RowSpan span;
    Ptr srcRow;
    unsigned short srcBit, srcStride;
    short dstBit, shift;
    short depth, y, group;
    unsigned long *in, *out;
    unsigned long saved[5], previous, value, edge;
    Boolean prefetched;

    dest = PortBits(dest);
    port = PortBits(&qd.thePort->portBits);
    area = *to;
    clip = dest->bounds;
    if (port->baseAddr == dest->baseAddr)
        clip = (**qd.thePort->clipRgn).rgnBBox;
    /* Test separation before clipping. DrawSprites can leave a dirty
       rectangle of zero width inside another sprite at a port edge. */
    if (clip.left >= area.right || clip.top >= area.bottom ||
        clip.right <= area.left || clip.bottom <= area.top)
        return;
    ClipBox(&area, &clip);
    if (area.bottom <= area.top)
        return;
    source = PortBits(source);
    depth = PixelDepth(dest);
    PlanSpan(&span, dest, &area, depth);
    srcBit = (from->left - source->bounds.left + area.left - to->left) * depth;
    dstBit = (area.left - dest->bounds.left) * depth;
    srcRow = StartOfRun(source, from->top - source->bounds.top + area.top - to->top,
                        srcBit >> 4);

    mode &= 3;
    shift = (dstBit & 15) - (srcBit & 15);
    prefetched = mode == srcCopy && shift >= 0 && span.groups <= 5;
    srcStride = source->rowBytes & 0x3fff;
    /* Even with zero groups the first long word is transferred. The
       general loop advances past it without deducting it from the row
       stride. The short copy path advances by the stride alone. */
    if (!span.groups) {
        span.groups = 1;
        if (!prefetched) {
            srcStride += 4;
            span.stride += 4;
        }
    }
    for (y = area.top; y < area.bottom; ++y) {
        in = (unsigned long *)srcRow;
        out = (unsigned long *)span.first;
        previous = 0;

        /* A partial first word supplies the leading bits when the
           source starts farther into its word than the destination. */
        if (shift < 0) {
            previous = *(unsigned short *)in;
            in = (unsigned long *)((Ptr)in + 2);
        }
        /* The short copy path reads the whole source row first. This
           matters if source and destination memory overlap. */
        if (prefetched)
            for (group = 0; group < span.groups; ++group)
                saved[group] = in[group];
        for (group = 0; group < span.groups; ++group) {
            short offset = shift < 0 ? shift + 16 : shift;
            unsigned long bits = prefetched ? saved[group] : in[group];
            if (offset)
                value = (previous << (32 - offset)) | (bits >> offset);
            else
                value = bits;
            previous = bits;
            edge = ~0UL;
            if (!group)
                edge = span.left;
            else if (group == span.groups - 1)
                edge = span.right;
            value &= edge;
            switch (mode) {
            case srcCopy:
                *out = (*out & ~edge) | value;
                break;
            case srcOr:
                *out |= value;
                break;
            case srcXor:
                *out ^= value;
                break;
            case srcBic:
                *out &= ~value;
                break;
            }
            ++out;
        }
        srcRow += srcStride;
        span.first += span.stride;
    }
}

/* DrawSprites uses the clear entry. An adjacent entry selects the
   all-ones fill through the same clipping and addressing calculations. */
static void ClearSpan(RowSpan *span, unsigned short rows)
{
    short group;
    unsigned long *dest;

    while (rows--) {
        dest = (unsigned long *)span->first;
        *dest++ &= ~span->left;
        if (span->groups > 1) {
            for (group = 1; group < span->groups - 1; ++group)
                *dest++ = 0;
            *dest &= ~span->right;
        }
        span->first += span->stride;
    }
}

/* Set only the covered bits in the end words. Every word between them
   lies entirely inside the span. */
static void FillSpan(RowSpan *span, unsigned short rows)
{
    short group;
    unsigned long *dest;

    while (rows--) {
        dest = (unsigned long *)span->first;
        *dest++ |= span->left;
        if (span->groups > 1) {
            for (group = 1; group < span->groups - 1; ++group)
                *dest++ = ~0UL;
            *dest |= span->right;
        }
        span->first += span->stride;
    }
}

static void PaintBackground(Rect *box, Boolean fill)
{
    BitMap *port;
    Rect area;
    RowSpan run;

    area = *box;
    ClipBox(&area, &(**qd.thePort->clipRgn).rgnBBox);
    if (area.right <= area.left || area.bottom <= area.top)
        return;
    port = PortBits(&qd.thePort->portBits);
    PlanSpan(&run, port, &area, PixelDepth(port));
    /* When the 16-bit rounding wraps, the first word is still
       painted. The jump then skips straight to the row countdown,
       leaving the pointer just past that word. */
    if (!run.groups)
        run.stride = sizeof(unsigned long);
    if (fill)
        FillSpan(&run, area.bottom - area.top);
    else
        ClearSpan(&run, area.bottom - area.top);
}

pascal void ClearBackground(Rect *box)
{
    PaintBackground(box, false);
}

pascal void FillBackground(Rect *box)
{
    PaintBackground(box, true);
}
