// Recovered hunt-scenery occlusion test at 0x004138d0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma code_seg(".text")

/**
 * Return one when a falling hunt target has moved behind the foreground
 * scenery for the current scene variant and can be removed.
 */
#include "hunt_water.inl"

#pragma code_seg()
#pragma optimize("", on)
