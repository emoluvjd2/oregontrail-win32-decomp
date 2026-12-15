#include <stdio.h>

int __write(int descriptor, const void *buffer, unsigned count);
/* A negative level encodes free buffer space. Only that case writes pending output. */
int fflush(FILE *stream)
{
    unsigned count;

    if (!stream) {
        flushall();
        return 0;
    }
    if (stream->token != (short)stream)
        return EOF;

    if (stream->level >= 0) {
        if ((stream->flags & _F_LBUF) || stream->curp == &stream->hold) {
            stream->level = 0;
            if (stream->curp == &stream->hold)
                stream->curp = stream->buffer;
        }
        return 0;
    }

    count = stream->bsize + stream->level + 1;
    stream->level -= count;
    stream->curp = stream->buffer;
    if (__write(stream->fd, stream->buffer, count) != count && !(stream->flags & _F_TERM)) {
        stream->flags |= _F_ERR;
        return EOF;
    }
    return 0;
}
