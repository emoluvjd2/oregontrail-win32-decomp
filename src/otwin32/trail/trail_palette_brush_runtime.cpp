// TRVBOX.CPP. GetGroundBrush and GetSkyBrush (Win16 18:10b2, 18:10ec).
#include "trvbox.h"
#include "../app/video_mode.h"

#pragma comment(lib, "gdi32.lib")

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Creates the foreground/ground brush from palette index 0xe3 or the nearest
// RGB color when the display is not using an indexed palette.
HBRUSH TrottyOxClass::GetGroundBrush(HDC hDC)
{
    if (ScreenMode::video_256 != 0) {
        return CreateSolidBrush(PALETTEINDEX(ScreenMode::kGroundPaletteIndex));
    }

    return CreateSolidBrush(GetNearestColor(hDC, RGB(58, 250, 0)));
}

// Creates the sky brush from palette index 0xe2 or the nearest recovered sky
// RGB color when the display is not using an indexed palette.
HBRUSH TrottyOxClass::GetSkyBrush(HDC hDC)
{
    if (ScreenMode::video_256 != 0) {
        return CreateSolidBrush(PALETTEINDEX(ScreenMode::kSkyPaletteIndex));
    }

    return CreateSolidBrush(GetNearestColor(hDC, RGB(99, 215, 250)));
}

#pragma optimize("", on)
#pragma code_seg()
