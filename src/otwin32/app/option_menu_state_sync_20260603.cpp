#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "main.h"
#include "application_runtime_lifecycle.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

char fontWarning[] =
    OT_TEXT_FONT_WARNING;

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP, lines 2021-2056.
// Create both sizes of MS Sans Serif. Warn if Windows supplies a main
// font whose measured height differs from the expected 20 pixels.
void MainWindow::SetupFonts()
{
    LOGFONTA logFont;
    TEXTMETRICA tm;
    HDC tempDC;

    logFont.lfHeight = 20;
    logFont.lfWidth = 16;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfItalic = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = ANSI_CHARSET;
    logFont.lfWeight = FW_SEMIBOLD;
    logFont.lfOutPrecision = OUT_RASTER_PRECIS;
    logFont.lfClipPrecision = CLIP_EMBEDDED;
    logFont.lfQuality = PROOF_QUALITY;
    logFont.lfPitchAndFamily = FF_SWISS;
    strncpy(
        logFont.lfFaceName,
        "MS Sans Serif",
        LF_FACESIZE - 1);

    Main::hFont = CreateFontIndirectA(&logFont);
    logFont.lfHeight = 16;
    logFont.lfWidth = 10;
    logFont.lfWeight = FW_MEDIUM;
    Main::hSmallFont = CreateFontIndirectA(&logFont);

    tempDC = GetDC(hWnd);
    SelectObject(tempDC, Main::hFont);
    GetTextMetricsA(tempDC, &tm);

    if (tm.tmHeight != 20) {
        MessageBoxA(
            0,
            fontWarning,
            "Font Error",
            MB_OK | MB_ICONEXCLAMATION);
    }

    ReleaseDC(hWnd, tempDC);
}

#pragma optimize("", on)
