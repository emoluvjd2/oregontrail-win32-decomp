/* Macintosh diskette game. The Display segment provides two 11,000-byte
   scratch handles for a packed row and its expanded fields. */
#include <Types.h>

#pragma segment UnPack

Handle imageBuffer, secondBuffer;

enum { signedDeltas, chainedIndices, packedIndices, rowCommand };
enum { literalRow, solidRow, copyByteRow, copyWordRow, repeatRow,
       compressedRow, changePalette };
enum { newPalette, reusePalette, shortenPalette };
enum { blockEncoding = 7 };

/* The sample width selects the row, with row zero unused. At three
   bits per sample, eight values fill three bytes. The third starts at
   bit 6 of byte 0 and crosses into byte 1. fieldByte and fieldShift
   locate its first bit before fieldMask selects the three bits. */
short fieldShift[8][8] = {
    {0},
    {0, 1, 2, 3, 4, 5, 6, 7},
    {0, 2, 4, 6},
    {0, 3, 6, 1, 4, 7, 2, 5},
    {0, 4},
    {0, 5, 2, 7, 4, 1, 6, 3},
    {0, 6, 4, 2},
    {0, 7, 6, 5, 4, 3, 2, 1}
};
short fieldByte[8][8] = {
    {0}, {0}, {0},
    {0, 0, 0, 1, 1, 1, 2, 2},
    {0},
    {0, 0, 1, 1, 2, 3, 3, 4},
    {0, 0, 1, 2},
    {0, 0, 1, 2, 3, 4, 5, 6}
};
short fieldsPerGroup[8] = {0, 8, 4, 8, 2, 8, 4, 8};
short bytesPerGroup[8] = {0, 1, 1, 3, 1, 5, 3, 7};
short fieldMask[8] = {0, 1, 3, 7, 15, 31, 63, 127};
unsigned char paletteCount;
unsigned char paletteIndex[256];

/* The Main segment supplies the unsigned bit extractor, fixed-
   width run decoder and palette decoder used by the other modes. */
pascal void UnpackFields(const unsigned char *input, unsigned char *output,
                         unsigned short lastIndex, unsigned short bits);
pascal unsigned short UnpackRuns(const unsigned char *input, unsigned char *output,
                                 unsigned short count, unsigned short run,
                                 unsigned short previous);
pascal unsigned short ExpandPaletteIndices(const unsigned char *input,
                                          unsigned char *output, unsigned short count,
                                          unsigned short bits, const unsigned char *palette);

unsigned char *paletteRows[350];
Boolean swapColors;
unsigned char replaceOne, replaceTwo;

void ExpandSigned(const unsigned char *input, unsigned char *output,
                  unsigned short limit, unsigned short bits);
unsigned short ApplyDeltas(const unsigned char *input, unsigned char *output,
                           unsigned short width, unsigned short bits);
unsigned short UnpackBlocks(const unsigned char *input, unsigned char *output,
                            unsigned short length);

/* The Segment Loader brings this code into memory at startup. */
void LoadUnPackSegment(void)
{
}

/* Palette controls do not consume a row. A later control may use
   an earlier row's palette, either whole or with a shorter count. */
#define READ_PALETTE(data) \
    for (i = 0; i < paletteCount; ++i) \
        paletteIndex[i] = data[i + 1]; \
    if (swapColors) { \
        for (i = 0; i < paletteCount; ++i) { \
            if (paletteIndex[i] == 2) \
                paletteIndex[i] = replaceTwo; \
            if (paletteIndex[i] == 1) \
                paletteIndex[i] = replaceOne; \
        } \
    }

#define PACKED_BYTES(count, bits) (((count) * (bits) + 7) / 8)

/* Width and height are little-endian. Each command selects one
   of four row formats with the top two header bits. Skip the fifth
   byte of the image header. The return value skips any padding to
   make the record length even, regardless of its starting address. */
Ptr UnpackImage(Ptr source, Ptr pixels)
{
    unsigned short height, packedSize, samples;
    unsigned char *packed, *values, *data, *dest;
    unsigned short row;
    unsigned char header, format, run, table, operation, color;
    long length;
    /* The disk build passes the old count to UnpackRuns. Its Pascal
       implementation ignores that argument and always returns a new
       count. MPW C leaves it unset on the first row. Initialize it to
       zero when porting this routine to a different compiler. */
    unsigned short i, width, consumed;
    unsigned char bits;
    unsigned char *input;

    width = ((unsigned char *)source)[1] * 256 + ((unsigned char *)source)[0];
    height = ((unsigned char *)source)[3] * 256 + ((unsigned char *)source)[2];
    packed = (unsigned char *)*imageBuffer;
    values = (unsigned char *)*secondBuffer;
    input = (unsigned char *)source + 5;
    dest = (unsigned char *)pixels;
    row = 0;
    /* Rows have a fixed output width but a variable input size.
       Follow the decoder's byte count to find the next header. */
    while (row < height) {
        dest = (unsigned char *)pixels + row * width;
        header = *input;
        ++input;
        format = (header >> 6) & 3;
        switch (format) {
        case signedDeltas:     /* signed palette deltas */
            bits = (header >> 3) & 7;
            run = header & 7;
            samples = (unsigned short)(input[1] * 256) + input[0];
            /* Run code 7 selects blocks, codes 1 to 6 give the run width,
               and zero leaves the packed fields directly in the input. */
            if (run == blockEncoding) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackBlocks(input + 2, packed, packedSize);
                input += consumed + 2;
                ExpandSigned(packed, values, samples, bits);
            } else if (run > 0) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackRuns(input + 2, packed, packedSize, run, consumed);
                input += consumed + 2;
                ExpandSigned(packed, values, samples, bits);
            } else {
                ExpandSigned(input + 2, values, samples, bits);
                input += PACKED_BYTES(samples, bits) + 2;
            }
            consumed = ApplyDeltas(values, dest, width, bits);
            ++row;
            break;
        case chainedIndices:     /* each palette index starts at zero and may span several fields */
            bits = (header >> 3) & 7;
            run = header & 7;
            samples = input[1] * 256 + input[0];
            if (run == blockEncoding) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackBlocks(input + 2, packed, packedSize);
                input += consumed + 2;
                UnpackFields(packed, values, samples, bits);
            } else if (run > 0) {
                data = input + 2;
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackRuns(data, packed, packedSize, run, consumed);
                input += consumed + 2;
                UnpackFields(packed, values, samples, bits);
            } else {
                data = input + 2;
                UnpackFields(data, values, samples, bits);
                input += PACKED_BYTES(samples, bits) + 2;
            }
            consumed = ExpandPaletteIndices(values, dest, width, bits, paletteIndex);
            ++row;
            break;
        case packedIndices:     /* packed palette indices */
            bits = (header >> 3) & 7;
            run = header & 7;
            data = input;
            if (run == blockEncoding) {
                packedSize = PACKED_BYTES(width, bits);
                consumed = UnpackBlocks(input, packed, packedSize);
                input += consumed;
                data = packed;
            } else if (run > 0) {
                packedSize = PACKED_BYTES(width, bits);
                consumed = UnpackRuns(input, packed, packedSize, run, consumed);
                input += consumed;
                data = packed;
            }
            UnpackFields(data, values, width, bits);
            consumed = PACKED_BYTES(width, bits);
            if (run == 0)
                input += consumed;
            for (i = 0; i < width; ++i)
                dest[i] = paletteIndex[values[i]];
            ++row;
            break;
        case rowCommand:     /* whole rows and palette changes */
            operation = (header >> 3) & 7;
            switch (operation) {
            case literalRow:
                /* Remap literal bytes in the source only
                   after copying each one to the output. */
                for (i = 0; i < width; ++i) {
                    dest[i] = input[i];
                    if (swapColors) {
                        if (input[i] == 2)
                            input[i] = replaceTwo;
                        if (input[i] == 1)
                            input[i] = replaceOne;
                    }
                }
                input += width;
                ++row;
                break;
            case solidRow:
                color = *input;
                if (swapColors) {
                    if (color == 2)
                        color = replaceTwo;
                    if (color == 1)
                        color = replaceOne;
                }
                for (i = 0; i < width; ++i)
                    dest[i] = color;
                ++input;
                ++row;
                break;
            /* These two commands name an absolute row number.
               Only the number of bytes used for that number changes. */
            case copyByteRow:
                data = (unsigned char *)pixels + input[0] * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                ++input;
                ++row;
                break;
            case copyWordRow:
                data = (unsigned char *)pixels + (input[0] + input[1] * 256) * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                input += 2;
                ++row;
                break;
            case repeatRow:
                data = (unsigned char *)pixels + (row - 1) * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                ++row;
                break;
            case compressedRow:
                run = header & 7;
                data = input;
                if (run == blockEncoding)
                    consumed = UnpackBlocks(input, dest, width);
                else
                    consumed = UnpackRuns(input, dest, width, run, consumed);
                input += consumed;
                ++row;
                break;
            /* Palette references count rows backward. A shortened
               palette takes its new count from this command and its
               colors from the start of the earlier table. */
            case changePalette:
                table = header & 7;
                switch (table) {
                case newPalette:
                    paletteRows[row] = input;
                    paletteCount = *input;
                    READ_PALETTE(input)
                    input += paletteCount + 1;
                    break;
                case shortenPalette:
                    paletteCount = *input;
                    data = paletteRows[row - input[1]];
                    READ_PALETTE(data)
                    input += 2;
                    break;
                case reusePalette:
                    data = paletteRows[row - input[0]];
                    paletteCount = *data;
                    READ_PALETTE(data)
                    ++input;
                    break;
                }
                break;
            }
            break;
        }
    }
    length = (Ptr)input - source;
    if (length % 2)
        ++input;
    return (Ptr)input;
}

/* Read a little-endian word even when the field fits one byte.
   The loop includes the sample at the supplied limit. */
void ExpandSigned(const unsigned char *input, unsigned char *output,
                  unsigned short limit, unsigned short bits)
{
    unsigned long base, written, offset, mask, count, stride;
    unsigned long position[8], shift[8];
    unsigned long i, value, field;

    for (i = 0; i < 8; ++i) {
        position[i] = fieldByte[bits][i];
        shift[i] = fieldShift[bits][i];
    }
    mask = fieldMask[bits];
    count = fieldsPerGroup[bits];
    stride = bytesPerGroup[bits];
    base = 0;
    written = 0;
    field = 0;
    while (written <= limit) {
        offset = position[field];
        i = base + offset;
        value = input[i];
        ++i;
        value += input[i] * 256;
        offset = shift[(unsigned)field];
        value = (value >> offset) & mask;
        if (value & (1UL << (bits - 1)))
            value |= 255UL << (bits - 1);
        output[written] = value;
        ++written;
        ++field;
        if (field == count) {
            field = 0;
            base += stride;
        }
    }
}

/* Both limits extend a signed delta into the next sample. Wrap
   the resulting index within this row's palette, then emit a pixel. */
unsigned short ApplyDeltas(const unsigned char *input, unsigned char *output,
                           unsigned short width, unsigned short bits)
{
    signed char minimum;
    signed char maximum;
    unsigned short i, consumed;
    signed char delta, index;
    const signed char *deltas = (const signed char *)input;

    /* Begin at palette entry zero. For three-bit fields, the two
       continuation values are -4 and +3. Each consumes another field
       before the current pixel can be drawn. */
    maximum = 0;
    index = maximum;
    maximum = 1;
    bits--;
    for (i = 0; i < bits; ++i)
        maximum *= 2;
    minimum = 0 - maximum--;

    for (consumed = 0, i = 0; i < width; ++i) {
        delta = deltas[consumed++];
        while (delta == maximum || delta == minimum) {
            index += delta;
            delta = deltas[consumed++];
        }
        index += delta;
        if (index < 0)
            index += paletteCount;
        if (index > paletteCount - 1)
            index = index - paletteCount;
        output[i] = paletteIndex[index];
    }
    return consumed;
}

/* This stream uses a different encoding from Display's columns.
   Headers above 127 introduce literal bytes. Lower headers give the
   repeat count minus one, followed by a block width and its bytes.
   Input must expand to whole blocks. Return the source bytes consumed. */
unsigned short UnpackBlocks(const unsigned char *input, unsigned char *output,
                            unsigned short length)
{
    unsigned short written = 0;
    unsigned short consumed = 0;
    unsigned short i, offset, width;
    unsigned char count;

    while (written < length) {
        count = input[consumed];
        if (count > 127) {
            /* A header of 128 introduces one literal. The input
               advances by the literal count plus the header itself. */
            for (i = 0; i < count - 127; ++i)
                output[written++] = input[consumed + i + 1];
            consumed += count - 126;
        } else {
            ++consumed;
            width = input[consumed];
            for (i = 0; i < count + 1; ++i)
                for (offset = 1; offset <= width; ++offset)
                    output[written++] = input[consumed + offset];
            consumed += width + 1;
        }
    }
    return consumed;
}
