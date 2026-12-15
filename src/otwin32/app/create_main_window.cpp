#define STRICT
#include <windows.h>
#include "application_runtime_lifecycle.h"
#include "main.h"
#include "gendlg.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Allow for the frame, menu and caption around a 640-by-440 play area.
// Only the saved top-left corner affects the new window's position.
void MainWindow::CreateMainWindow()
{
    RECT rect;
    OSVERSIONINFOA version;
    int frameWidth;
    int frameHeight;
    int wndHeight;
    int wndWidth;

    if (!registered && !Main::hPrevInstance) {
        Register();
        registered = TRUE;
    }

    frameWidth = GetSystemMetrics(SM_CXBORDER);
    frameHeight = GetSystemMetrics(SM_CYBORDER);
    version.dwOSVersionInfoSize = sizeof(version);
    GetVersionExA(&version);
    if (version.dwMajorVersion > 3) {
        frameWidth += GetSystemMetrics(SM_CXEDGE);
        frameHeight += GetSystemMetrics(SM_CYEDGE);
    }

    wndWidth = frameWidth * 2 + 640;
    wndHeight = GetSystemMetrics(SM_CYMENU) + GetSystemMetrics(SM_CYCAPTION) +
        frameHeight * 2 + 440;
    rect.left = 0;
    rect.top = 0;
    rect.right = wndWidth;
    rect.bottom = wndHeight;
    GetLastDlgLoc("Oregon Trail Window", &rect);

    hWnd = CreateWindowExA(
        0,
        szClassName,
        "The Oregon Trail",
        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        rect.left,
        rect.top,
        wndWidth,
        wndHeight,
        0,
        0,
        static_cast<HINSTANCE>(Main::hInstance),
        this);
    if (hWnd == 0) {
        FatalAppExitA(0, OT_TEXT_MAIN_WINDOW);
    }
}

#pragma optimize("", on)
