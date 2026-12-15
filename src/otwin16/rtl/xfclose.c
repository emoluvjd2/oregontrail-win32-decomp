#include <stdio.h>

/* Close every open stream, including permanent files. */
void _xfclose(void)
{
    unsigned i;
    FILE *stream;

    i = 0;
    stream = _streams;
    if (i < _nfile) {
        do {
            if (stream->flags & _F_RDWR)
                fclose(stream);
            ++stream;
            ++i;
        } while (i < _nfile);
    }
}
