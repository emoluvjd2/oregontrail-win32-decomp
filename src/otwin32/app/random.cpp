#include <stdlib.h>
#include "random.h"
#include <time.h>

// Returns a pseudo-random value in [0, limit). The original lazily seeds
// the CRT generator from time(0) the first time this helper is called.
#pragma optimize("s", off)
#pragma optimize("t", on)
int random(int limit)
{
    static int seeded = 0;
    if (seeded == 0) {
        int seed = static_cast<int>(time(0));
        srand(seed);
        seeded = 1;
    }

    int scaled_random = rand() * limit;
    return scaled_random / 0x8000;
}
#pragma optimize("", on)
