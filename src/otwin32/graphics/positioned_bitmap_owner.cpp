#include "../trail/trail_display_windows.h"
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "positioned_bitmap_descriptor_state.h"

LandmarkDisplay::~LandmarkDisplay()
{
    delete landmarkDIB;
}
