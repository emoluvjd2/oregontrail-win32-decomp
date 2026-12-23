/* Configuration requests expire after a delay. */
#include "main.h"

#pragma segment Main

/* Config timestamps the pending change. Main uses an absolute
   deadline, so a tick counter wrap can cause an early reset. */
void CheckConfigTimeout(void)
{
    if (configPending && configTick + 900 <= TickCount())
        ResetConfig();
}
