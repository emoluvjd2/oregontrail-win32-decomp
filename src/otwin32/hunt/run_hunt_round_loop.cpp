// Hunt-round message and animation loop at 0x00414ba0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#include <windows.h>
#include "../app/main.h"
#include <mmsystem.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

static __inline void CheckHuntTimeLimit(Hunt* state,
                                        unsigned long start_tick)
{
    if (timeGetTime() - start_tick >= static_cast<unsigned long>(Main::huntTime * 1000))
    {
        state->hunt_done = 1;
    }
}
// Give accelerators and dialog navigation first chance at the message.
// Only unhandled messages reach the normal window procedure here.
static __inline void DispatchHuntMessage(HWND dialog, MSG& message)
{
    PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
    if (TranslateAcceleratorA(message.hwnd, Main::hAccelerators, &message) == 0 &&
        IsDialogMessageA(dialog, &message) == 0)
    {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}
static __inline void SpawnActiveHuntTarget(Hunt* state)
{
    if (state->animate == 1 && state->start_animation == 1)
    {
        state->AddAnimal();
    }
}
/**
 * Pump dialog messages and advance the active hunt round until its configured
 * duration expires, the dialog marks it complete, or WM_QUIT arrives.
 */
int Hunt::HuntMessageLoop(void* dialog)
{
    unsigned long start_tick;
    int result;
    MSG message;

    cycle_tic = 0;
    result = 1;
    start_tick = timeGetTime();

    while (hunt_done == 0)
    {
        if (PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE) != 0)
        {
            if (message.message == WM_QUIT)
            {
                result = 0;
                hunt_done = 1;
            }
            else
            {
                DispatchHuntMessage(static_cast<HWND>(dialog), message);
            }
        }
        else
        {
            if (animate == 1)
            {
                CheckHuntTimeLimit(this, start_tick);
                SpawnActiveHuntTarget(this);
            }

            if (start_animation == 1 && animate == 1)
            {
                timeGetTime();
                MoveBullet(huntDC);
                MoveAnimal(huntDC);
                MoveBullet(huntDC);
            }
        }
    }

    return result;
}

#pragma optimize("", on)
