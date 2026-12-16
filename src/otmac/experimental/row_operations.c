/* The CD uses the last width operations of a row of 460. These
   standalone comparisons exercise the entire straight-line sequence.
   The disc's dispatch, stride handling and returns belong to the
   enclosing procedures and remain separate from this experiment. */
#include <Types.h>

#pragma segment Animator
/* Full optimization lets MPW C keep the output cursor and pixel in
   temporary registers. This setting is specific to the comparison. */
#pragma opt full

#define TEN(op) op op op op op op op op op op
#define FIFTY(op) TEN(op) TEN(op) TEN(op) TEN(op) TEN(op)
#define ROW(op) \
    FIFTY(op) FIFTY(op) FIFTY(op) FIFTY(op) FIFTY(op) \
    FIFTY(op) FIFTY(op) FIFTY(op) FIFTY(op) TEN(op)

/* Each row leaves the cursor one pixel beyond the last output.
   Returning it keeps that final advance observable to the compiler. */
pascal Ptr CopyPixelRow(Ptr source, Ptr dest)
{
    Ptr from = source;
    Ptr to = dest;

    ROW(*to++ = *from++;)
    return to;
}

pascal Ptr MaskPixelRow(Ptr source, Ptr dest)
{
    Ptr from = source;
    Ptr to = dest;
    char pixel;

    /* Index zero leaves the previous destination pixel unchanged. */
    ROW(if ((pixel = *from++)) *to = pixel; ++to;)
    return to;
}
