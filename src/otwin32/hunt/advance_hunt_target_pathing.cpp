// Scene-specific hunt-target pathing recovered from 0x00413030.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "hunt_runtime_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

/**
 * Apply the current hunt scene's travel-lane rules after a target moves.
 *
 * A target can turn around at a scenery boundary or be removed after it
 * leaves the playable area.  The direction sampled at entry is intentional:
 * each scene id selects at most one of the rule groups below.
 */
#include "hunt_bounds.inl"

#pragma optimize("", on)
