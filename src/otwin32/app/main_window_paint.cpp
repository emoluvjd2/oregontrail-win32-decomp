#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "main.h"
#include "application_runtime_lifecycle.h"


#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

void DisplayIdent(HDC dc);

#pragma optimize("s", off)
#pragma optimize("t", on)

// MainWindow::Paint at 0x00404880.
// Draw the four frame pieces on every repaint. While the splash is
// visible, draw it over the frame and restart its four-second timer.
void MainWindow::Paint()
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(hWnd, &paint);

    SelectPalette(dc, Main::hPal, 0);
    RealizePalette(dc);

    frame1.Display(dc);
    frame2.Display(dc);
    frame3.Display(dc);
    frame4.Display(dc);

    if (showSplash != 0) {
        splash->Display(dc);
        if (Main::cdROMversion == 0) {
            DisplayIdent(dc);
        }
        hTimer = SetTimer(hWnd, 0x02bc, 0x0fa0, 0);
    }

    EndPaint(hWnd, &paint);
}

#pragma optimize("", on)
