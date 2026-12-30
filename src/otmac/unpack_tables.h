/* The production table unit and the separate decoder test program
   each own one copy of these segment-local constants. */
/* clang-format off */
/* Main unpacks fields of one to seven bits. A group ends at the first
   byte boundary. Each field starts at input[byteOffset] >> rightShift.
   The widths index the masks and group sizes directly. For the two
   position tables the first row describes one-bit fields. */
typedef struct {
    unsigned char mask[8];
    unsigned short groupBytes[8];
    unsigned short groupFields[8];
    unsigned char byteOffset[7][8];
    unsigned char rightShift[7][8];
} FieldTables;

#define FIELD_MASKS { 0, 1, 3, 7, 15, 31, 63, 127 }

const FieldTables unpackTables = {
    FIELD_MASKS,
    { 0, 1, 1, 3, 1, 5, 3, 7 },
    { 0, 8, 4, 8, 2, 8, 4, 8 },
    {
        { 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 1, 1, 1, 2, 2 },
        { 0, 0 },
        { 0, 0, 1, 1, 2, 3, 3, 4 },
        { 0, 0, 1, 2 },
        { 0, 0, 1, 2, 3, 4, 5, 6 }
    },
    {
        { 0, 1, 2, 3, 4, 5, 6, 7 },
        { 0, 2, 4, 6 },
        { 0, 3, 6, 1, 4, 7, 2, 5 },
        { 0, 4 },
        { 0, 5, 2, 7, 4, 1, 6, 3 },
        { 0, 6, 4, 2 },
        { 0, 7, 6, 5, 4, 3, 2, 1 }
    }
};

/* ExpandPaletteIndices continues a palette index when all field bits are set. */
const unsigned char indexContinuation[8] = FIELD_MASKS;
