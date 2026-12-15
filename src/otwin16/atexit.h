#ifndef OTWIN_DLL_ATEXIT_H
#define OTWIN_DLL_ATEXIT_H

typedef void (far *TerminationProc)(void);

// In separate builds -Fc lets exit.c use the storage owned by atexit.c.
int _atexitcnt;
TerminationProc _atexittbl[32];

#endif
