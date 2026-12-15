#include "main.h"
#include "application_runtime_lifecycle.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include <windows.h>

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

void MainWindow::LoadFrame()
{
    RECT client_rect;

    GetClientRect(hWnd, &client_rect);

    frame1.LoadRes(Main::hInstance, 3000);
    frame2.LoadRes(Main::hInstance, 3001);
    frame3.LoadRes(Main::hInstance, 3002);
    frame4.LoadRes(Main::hInstance, 3003);

    // Anchor the lower border to the client area on a short display.
    if (client_rect.bottom < frame4.rect.bottom) {
        int top = client_rect.bottom - frame4.height;
        frame4.y = (short)top;
        frame4.rect.top = top;
        frame4.rect.bottom = client_rect.bottom;
    }
}

#pragma optimize("", on)
