#include <Types.h>

#pragma segment Main

#include "unpack_tables.h"

/* These C models use the same Pascal calling conventions
   as the five string and image helpers in the Main segment. */
pascal void CopyString(const unsigned char *source, unsigned char *destination)
{
    short count = *source;

    do {
        *destination++ = *source++;
    } while (count--);
}

/* Start is the number of characters left unchanged. Expand the
   suffix first when growing, or move it last when shrinking. */
pascal void EditString(Str255 text, unsigned char start, unsigned char length,
                       ConstStr255Param replacement)
{
    short change, suffix, count;
    unsigned char *from, *to;

    change = -length;
    if (replacement) {
        change = replacement[0] - length;
        if (change > 0) {
            suffix = text[0] - start - length;
            from = text + text[0] + 1;
            to = from + change;
            text[0] += change;
            while (suffix--)
                *--to = *--from;
        }
        count = *replacement++;
        replacement += count;
        to = text + start + length + change + 1;
        while (count--)
            *--to = *--replacement;
    }
    if (change < 0) {
        suffix = text[0] - start - length;
        text[0] += change;
        from = text + start + length + 1;
        to = from + change;
        while (suffix--)
            *to++ = *from++;
    }
}

/* The third argument is the final index, so a row ends after its
   last field. Each group starts on a byte boundary. Within a group
   the two tables select a little-endian pair and its bit offset. */
pascal void UnpackFields(const unsigned char *input, unsigned char *output,
                         unsigned short lastIndex, unsigned short bits)
{
    unsigned char *end = output + lastIndex;
    unsigned char mask = unpackTables.mask[bits];
    short bytes = unpackTables.groupBytes[bits];
    short fields = unpackTables.groupFields[bits];
    const unsigned char *offsets = unpackTables.byteOffset[bits - 1];
    const unsigned char *shifts = unpackTables.rightShift[bits - 1];
    unsigned short group = 0;
    short field = 0;

    while (output <= end) {
        /* Sign-extend the group offset before adding the field offset. */
        const unsigned char *from = input + (short)group + offsets[field];
        unsigned short pair = (from[1] << 8) | from[0];

        *output++ = (pair >> shifts[field]) & mask;
        if (++field == fields) {
            field = 0;
            group += bytes;
        }
    }
}

/* With the high bit set, the lower seven bits give a literal length
   minus one. Otherwise repeat one group of run bytes. Finish the
   current packet before checking the output length. Only the packet
   start uses a signed word offset. The last argument is unused. */
pascal unsigned short UnpackRuns(const unsigned char *input, unsigned char *output,
                                 unsigned short count, unsigned short run,
                                 unsigned short previous)
{
    unsigned char *end = output + (short)count;
    unsigned short consumed = 0;

    while (output < end) {
        const unsigned char *packet = input + (short)consumed;
        short marker = *packet++;
        short repeats, length, i;

        if (marker > 127) {
            length = marker - 127;
            for (i = 0; i < length; ++i)
                *output++ = packet[i];
        } else {
            length = run;
            for (repeats = 0; repeats <= marker; ++repeats) {
                for (i = 0; i < length; ++i)
                    *output++ = packet[i];
            }
        }
        consumed += length + 1;
    }
    return consumed;
}

/* Continue a palette index whenever the current field is all ones.
   Start a fresh sum for each output byte and allow 8-bit wraparound.
   Every input lookup uses the signed low word of the byte count. */
pascal unsigned short ExpandPaletteIndices(const unsigned char *input,
                                          unsigned char *output, unsigned short count,
                                          unsigned short bits, const unsigned char *palette)
{
    unsigned short consumed = 0;
    short i = 0;
    unsigned char continuation = indexContinuation[bits];
    unsigned char part, index;

    do {
        index = 0;
        do {
            part = input[(short)consumed++];
            index += part;
        } while (part == continuation);
        *output++ = palette[index];
    } while (++i < (short)count);
    return consumed;
}
