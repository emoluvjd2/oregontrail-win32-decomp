// TRAVEL.CPP.

#include "travel_class.h"
#include "trail_display_windows.h"
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This source must be compiled with 32-bit MSVC."
#endif

#include "trail_map_composite.h"
#include "../river/river.h"

#include "trvbox.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Win32 checks the two callback addresses and ignores both results.
// The travel dialog owns the five objects deleted below.
void TravelClass::Cleanup()
{
    IsBadCodePtr((FARPROC)lpGBDlgProc);
    IsBadCodePtr((FARPROC)lpStatusDlgProc);

    delete riverCrossing;
    delete trailLog;
    delete landmarkDisplay;
    delete trottyOx;
    delete map;
}

#pragma optimize("", on)
