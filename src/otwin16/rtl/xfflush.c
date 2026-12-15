#include <stdio.h>

/* The CD flushes stdin through stdaux on exit. */
void _xfflush(void)
{
    unsigned remaining;
    FILE *stream;

    for (remaining = 4, stream = _streams; remaining; --remaining, ++stream) {
        if (stream->flags & _F_RDWR)
            fflush(stream);
    }
}
