/* Optional Wine environment for 32-bit glibc with 64-bit time.
 * Model one UTC clock reading for the process we launch and another
 * for its children. The Windows programs and their files are unchanged.
 * Forward elapsed-time requests so that Wine's timers keep working. */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#define _TIME_BITS 64
#include <dlfcn.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int clock_gettime(clockid_t clock, struct timespec *result)
{
    if (clock == CLOCK_REALTIME || clock == CLOCK_REALTIME_COARSE) {
        const char *epoch = getenv("WINE_UTC");
        const char *child = getenv("WINE_CHILD_UTC");
        const char *parent = getenv("WINE_CLOCK_PID");

        if (child && *child && parent && atoi(parent) != getpid())
            epoch = child;
        if (epoch && *epoch) {
            result->tv_sec = strtoll(epoch, NULL, 10);
            result->tv_nsec = 0;
            return 0;
        }
    }

    /* The i386 headers export clock_gettime under this name with time64. */
    int (*system_clock)(clockid_t, struct timespec *);
    system_clock = dlsym(RTLD_NEXT, "__clock_gettime64");
    if (!system_clock)
        abort();
    return system_clock(clock, result);
}
