#define WIN32_LEAN_AND_MEAN
#include "travel_class.h"
#include <mmsystem.h>

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "winmm.lib")

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Spend two seconds cycling river colors. The loop can hit the same
// 200 ms boundary more than once before the clock advances.
int TravelClass::WaitAtRiver(HWND)
{
    DWORD start_tick = timeGetTime();

    tics = 1;
    for (;;) {
        DWORD elapsed = timeGetTime() - start_tick;
        if (elapsed >= 2000) {
            break;
        }

        if (elapsed % 200 == 0) {
            ++tics;
            CycleColors();
        }
    }

    return 0;
}

#pragma optimize("", on)
#pragma code_seg()
