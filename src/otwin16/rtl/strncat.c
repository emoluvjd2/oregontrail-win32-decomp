#include <mem.h>
#include <string.h>
/* The limit counts source characters. The trailing null occupies one more byte. */
char *strncat(char *destination, const char *source, size_t count)
{
    size_t start = strlen(destination);
    size_t length = strlen(source);
    if (length > count)
        length = count;
    movmem(source, destination + start, length);
    *(destination + start + length) = '\0';
    return destination;
}
