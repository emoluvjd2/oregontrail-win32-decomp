/* Initialize the five standard devices and any remaining file slots. */
#include <stdio.h>
#include <io.h>

/* -Fc shares the DOS handle modes with FILES2. */
unsigned _openfd[_NFILE_];

#ifndef OTWIN_DIRECT_STREAMS
static void near initializeBuffer(FILE near *stream, int terminalMode)
{
    if (!isatty(stream->fd))
        stream->flags &= ~_F_TERM;
    setvbuf(stream, NULL, (stream->flags & _F_TERM) ? terminalMode : _IOFBF, BUFSIZ);
}
#endif
/* Reserve the five device slots and choose buffering for redirected input and output. */
void near _setupio(void)
{
    FILE near *stream;
    unsigned i;

    for (i = 5, stream = &_streams[5]; i < _nfile; ++i, ++stream) {
        _openfd[i] = 0;
        stream->fd = -1;
        stream->token = (short)stream;
    }

#ifdef OTWIN_DIRECT_STREAMS
    if (!isatty(stdin->fd))
        stdin->flags &= ~_F_TERM;
    setvbuf(stdin, NULL, (stdin->flags & _F_TERM) ? _IOLBF : _IOFBF, BUFSIZ);
    if (!isatty(stdout->fd))
        stdout->flags &= ~_F_TERM;
    setvbuf(stdout, NULL, (stdout->flags & _F_TERM) ? _IONBF : _IOFBF, BUFSIZ);
#else
    initializeBuffer(stdin, _IOLBF);
    initializeBuffer(stdout, _IONBF);
#endif
}

/* The startup table uses a 16-bit code offset for a near call. */
struct StartupEntry {
    unsigned char farCall;
    unsigned char priority;
    void (near *routine)(void);
    unsigned segment;
};

static struct StartupEntry initializeStreams = {0, 2, _setupio, 0};
