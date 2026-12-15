#include <string.h>

char *_stpcpy(char *destination, const char *source)
{
    size_t length = strlen(source);
    memcpy(destination, source, length + 1);
    return destination + length;
}
