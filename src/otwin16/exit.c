// The EXE and CD DLL share the callback storage in atexit.c.
#if defined(__MEDIUM__) || defined(OTWIN_EXE) || defined(OTWIN_SPLIT_EXIT)
#include "atexit.h"
#else
// The BC5 large-model comparison compiles both functions in one object.
#include "atexit.c"
#endif

void _cleanup(void);
void _restorezero(void);
void _checknull(void);
void _terminate(int result);

// File routines can replace these hooks when a stream opens.
static void NoStreams(void) {}
TerminationProc _exitbuf = NoStreams;
TerminationProc _exitfopen = NoStreams;
TerminationProc _exitopen = NoStreams;
// A quick exit skips callbacks and stream cleanup but still checks memory.
static void pascal near Finish(int quick, int keepProcess, int result)
{
    if (!quick) {
        while (_atexitcnt)
            _atexittbl[--_atexitcnt]();
        _cleanup();
        _exitbuf();
    }
    _restorezero();
    _checknull();
    // Both cleanup-only calls return without closing the files.
    if (!keepProcess) {
        if (!quick) {
            _exitfopen();
            _exitopen();
        }
        _terminate(result);
    }
}

void exit(int result)  { Finish(0, 0, result); }
void _exit(int result) { Finish(1, 0, result); }
void _cexit(void)      { Finish(0, 1, 0); }
void _c_exit(void)     { Finish(1, 1, 0); }
