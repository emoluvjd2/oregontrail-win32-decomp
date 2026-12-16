/* Display converts pairs of indexed pixels to a packed four-bit image.
 * The first lookup supplies the high nibble, the second the low nibble. */
unsigned char paletteToNibble[256] = {
    CD_PALETTE(paletteToNibble)
};

#pragma segment Display

/* Two adjacent palette indices occupy one output byte. The packed
   row is always byte-aligned, so the remainder is always zero. */
short ReducePixels(unsigned char *source, short height, short stride)
{
    short x, padding;
    unsigned char *destination;
    unsigned char *map = paletteToNibble;
    unsigned char *pixels = source;

    destination = pixels;
    stride /= 2;
    padding = stride % 1;
    while (height--) {
        for (x = 0; x < stride; x++) {
#ifdef applec
            /* MPW C 3.2.4 reads left to right here. The original
               advances the cursor once per fetch. ISO C leaves
               these two updates unsequenced. */
            *destination++ = (map[*pixels++] << 4) + map[*pixels++];
#else
            *destination++ = (map[pixels[0]] << 4) + map[pixels[1]];
            pixels += 2;
#endif
        }
        if (padding)
            *destination++ = 0;
    }
    if (padding)
        stride++;
    return stride;
}
