/* Read-only lookup tables in the Main and Animator code resources.
   Their addresses are relative to the routines, outside the A5 globals. */
/* clang-format off */

#include "unpack_tables.h"

/* Animator enters a row of 460 pixel operations at the suffix which
   draws the requested width. The table index is width minus one.
   There is no offset for a full-width row on the disc. */
enum { rowPixels = 460, maskPixelBytes = 8, copyPixelBytes = 2 };

#define OFFSET(width, bytes) ((rowPixels - (width)) * (bytes))
#define TEN(w, b) \
    OFFSET(w, b), OFFSET(w+1, b), OFFSET(w+2, b), OFFSET(w+3, b), \
    OFFSET(w+4, b), OFFSET(w+5, b), OFFSET(w+6, b), OFFSET(w+7, b), \
    OFFSET(w+8, b), OFFSET(w+9, b)
#define FIFTY(w, b) \
    TEN(w, b), TEN(w+10, b), TEN(w+20, b), TEN(w+30, b), TEN(w+40, b)
#define LAST_NINE(b) \
    OFFSET(451, b), OFFSET(452, b), OFFSET(453, b), OFFSET(454, b), \
    OFFSET(455, b), OFFSET(456, b), OFFSET(457, b), OFFSET(458, b), OFFSET(459, b)

const short maskRowOffsets[rowPixels-1] = {
    FIFTY(  1, maskPixelBytes), FIFTY( 51, maskPixelBytes), FIFTY(101, maskPixelBytes),
    FIFTY(151, maskPixelBytes), FIFTY(201, maskPixelBytes), FIFTY(251, maskPixelBytes),
    FIFTY(301, maskPixelBytes), FIFTY(351, maskPixelBytes), FIFTY(401, maskPixelBytes),
    LAST_NINE(maskPixelBytes)
};

const short copyRowOffsets[rowPixels-1] = {
    FIFTY(  1, copyPixelBytes), FIFTY( 51, copyPixelBytes), FIFTY(101, copyPixelBytes),
    FIFTY(151, copyPixelBytes), FIFTY(201, copyPixelBytes), FIFTY(251, copyPixelBytes),
    FIFTY(301, copyPixelBytes), FIFTY(351, copyPixelBytes), FIFTY(401, copyPixelBytes),
    LAST_NINE(copyPixelBytes)
};

/* QuickDraw counts from the high bit of a word. TransferBits and the
   background routines each keep a local copy of these 17 edge masks. */
#define EDGE(n) ((unsigned short)(0xffffUL << (16 - (n))))
#define EDGE_MASKS { \
    EDGE(0), EDGE(1), EDGE(2), EDGE(3), EDGE(4), EDGE(5), \
    EDGE(6), EDGE(7), EDGE(8), EDGE(9), EDGE(10), EDGE(11), \
    EDGE(12), EDGE(13), EDGE(14), EDGE(15), EDGE(16) }

const unsigned short transferEdges[17] = EDGE_MASKS;
const unsigned short backgroundEdges[17] = EDGE_MASKS;
