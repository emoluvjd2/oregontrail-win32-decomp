#ifndef OTWIN16_RANDOM_H
#define OTWIN16_RANDOM_H

// Borland 3.1 defines random inline. Redeclaring its argument after the
// SDK definition breaks this compiler when it emits the out-of-line copy.
// The separate builds use the routine provided by the USERGAME module.
#if defined(OTWIN_GROUPED) && __BORLANDC__ == 0x410
#include <stdlib.h>
#else
int random(int limit);
#endif

#endif
