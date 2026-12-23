/* Make assembler input for tables that travel with a movable code resource.
   MPW C lays out the arrays on the same 68000 as the game. The assembler
   needs the words in memory order, even for arrays of bytes. */
#include <Types.h>
#include <Files.h>
#include "pixel_tables.c"
#include "button_faces.h"

static int WriteTable(ConstStr255Param name, const void *table, long size)
{
    const unsigned char *bytes = table;
    const char *hex = "0123456789ABCDEF";
    char line[] = "        DC.W    $0000\n";
    char *digits = line + sizeof(line) - sizeof("0000\n");
    short file;
    long count;
    OSErr error;

    if (size & 1)
        return 1;
    error = Create(name, 0, 'MPS ', 'TEXT');
    if (error)
        return error;
    error = FSOpen(name, 0, &file);
    if (error)
        return error;

    /* Write the high byte first. All eight tables contain data only. */
    while (size > 0) {
        digits[0] = hex[bytes[0] >> 4];
        digits[1] = hex[bytes[0] & 15];
        digits[2] = hex[bytes[1] >> 4];
        digits[3] = hex[bytes[1] & 15];
        count = sizeof(line) - 1;
        error = FSWrite(file, &count, line);
        if (error || count != sizeof(line) - 1) {
            FSClose(file);
            return 1;
        }
        bytes += 2;
        size -= 2;
    }
    return FSClose(file);
}

int main(void)
{
    /* Only the CD has the wide row routines. */
#ifndef DISKETTE
    if (WriteTable("\pmaskRowOffsets.inc", maskRowOffsets, sizeof(maskRowOffsets)) ||
        WriteTable("\pcopyRowOffsets.inc", copyRowOffsets, sizeof(copyRowOffsets)))
        return 1;
#endif
    return WriteTable("\ptransferEdges.inc", transferEdges, sizeof(transferEdges)) ||
           WriteTable("\pbackgroundEdges.inc", backgroundEdges, sizeof(backgroundEdges)) ||
           WriteTable("\punpackTables.inc", &unpackTables, sizeof(unpackTables)) ||
           WriteTable("\pbuttonUp.inc", buttonUp, sizeof(buttonUp)) ||
           WriteTable("\pbuttonDown.inc", buttonDown, sizeof(buttonDown)) ||
           WriteTable("\pindexContinuation.inc", indexContinuation, sizeof(indexContinuation));
}
