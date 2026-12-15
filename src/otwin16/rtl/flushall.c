#include <stdio.h>

/* The CD calls fflush on every open file, including input streams. */
int flushall(void)
{
    FILE *stream;
    unsigned remaining;
    int count = 0;

    for (remaining = _nfile, stream = _streams; remaining--; ++stream) {
        if (stream->flags & _F_RDWR) {
            fflush(stream);
            ++count;
        }
    }
    return count;
}
