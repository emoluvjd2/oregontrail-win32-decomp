#include "atexit.h"
#if defined(__MEDIUM__) || defined(OTWIN_EXE) || defined(OTWIN_SPLIT_EXIT)
#include <dos.h>
#endif

int _atexitcnt = 0;

int atexit(TerminationProc handler)
{
    if (_atexitcnt == 32)
        return 1;
#if defined(__MEDIUM__) || defined(OTWIN_EXE) || defined(OTWIN_SPLIT_EXIT)
    // The table lives in DGROUP. Preserve both words of the far callback.
    ((TerminationProc near *)FP_OFF(_atexittbl))[_atexitcnt++] =
        (TerminationProc)MK_FP(FP_SEG(handler), FP_OFF(handler));
#else
    _atexittbl[_atexitcnt++] = handler;
#endif
    return 0;
}
