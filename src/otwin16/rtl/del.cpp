// The Win16 scalar delete releases memory through the C heap.
#include <stdlib.h>

void operator delete(void *memory)
{
    free(memory);
}
