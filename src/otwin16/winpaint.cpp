// OREGON.CPP. The complete module orders Paint and Register separately.
#include "window.h"
#include <string.h>

#ifndef OTWIN_GROUPED
#include "wndpaint.inl"
#include "wndreg.inl"
#endif

void MainWindow::SetupFonts()
{
    HDC tempDC;
    tagLOGFONT logFont;
    tagTEXTMETRIC tm;

    // The two sizes use the same face and character set.
    logFont.lfHeight = 20;
    logFont.lfWidth = 16;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfWeight = 600;
    logFont.lfItalic = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = 0;
    logFont.lfOutPrecision = 6;
    logFont.lfClipPrecision = 0x80;
    logFont.lfQuality = 2;
    logFont.lfPitchAndFamily = 0x20;
    strncpy(logFont.lfFaceName, "MS Sans Serif", 31);
    Main::hFont = CreateFontIndirect(&logFont);
    logFont.lfHeight = 16;
    logFont.lfWidth = 10;
    logFont.lfWeight = 500;
    Main::hSmallFont = CreateFontIndirect(&logFont);

    tempDC = GetDC(hWnd);
    SelectObject(tempDC, Main::hFont);
    GetTextMetrics(tempDC, &tm);
    if (tm.tmHeight != 20)
        MessageBox(0,
                   OT_TEXT_FONT_WARNING,
                   "Font Error", 0x30);
    ReleaseDC(hWnd, tempDC);
}
