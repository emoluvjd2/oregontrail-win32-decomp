/* The sound drivers call C routines. The Genus graphics library uses
   Pascal callbacks for the same far heap, including the free-space query. */

#include <alloc.h>
#include <ottext.h>
#include <stdio.h>
#include <stdlib.h>

#include "otalloc.h"

void Shutdown(void);

void *memalloc(unsigned long bytes)
{
    return AllocateMemory(bytes);
}

void memfree(void *block)
{
    FreeMemory(block);
}

/* Return to DOS text mode before reporting the failed allocation.
   The game cannot continue after shutting down the display and sound. */
void *pascal AllocateMemory(unsigned long bytes)
{
    void *block;

    block = farmalloc(bytes);
    if (!block) {
        Shutdown();
        fprintf(stderr, OT_OUT_OF_MEMORY);
        fprintf(stderr, OT_REMOVE_DRIVERS);
        fprintf(stderr, OT_RESTART);
        exit(-2);
    }
    return block;
}

int pascal FreeMemory(void *block)
{
    farfree(block);
    return 0;
}

unsigned long pascal MemoryAvailable(void)
{
    return farcoreleft();
}
