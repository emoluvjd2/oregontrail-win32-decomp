// STDLIB.H supplies an inline random(int). Keep that name local to the
// library so the other modules can call the same calculation by name.
namespace Runtime {
#include <stdlib.h>
}

int random(int limit)
{
    return (int)(((long)Runtime::rand() * limit) / (RAND_MAX + 1));
}
