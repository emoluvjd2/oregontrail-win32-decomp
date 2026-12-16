// Canonical no-op member callback used by the timed transition loop.

#include "travel_class.h"
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

void TravelClass::CycleColors()
{
}
