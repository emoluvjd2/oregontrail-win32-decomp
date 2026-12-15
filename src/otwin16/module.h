#ifndef OTWIN16_MODULE_H
#define OTWIN16_MODULE_H

// The full Borland 3.1 build compiles each original module together.
// Even an unused inline declaration affects its debugger records.
// The separate checks use ordinary definitions in individual objects.
#ifdef OTWIN_GROUPED
#define OTWIN_MODULE_INLINE inline
#else
#define OTWIN_MODULE_INLINE
#endif

#endif
