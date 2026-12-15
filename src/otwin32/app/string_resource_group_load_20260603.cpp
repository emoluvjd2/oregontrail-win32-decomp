#include "main.h"
#include "application_runtime_lifecycle.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include <windows.h>

#pragma optimize("s", off)
#pragma optimize("t", on)

void MainWindow::LoadSplash()
{
    RECT client_rect;

    GetClientRect(hWnd, &client_rect);

    DIBObj* bitmap =
        new DIBObj(
            Main::hInstance, 3004);

    int client_bottom = client_rect.bottom;
    splash = bitmap;

    // The opening image sits inside the four ten-pixel borders.
    if (client_bottom - client_rect.top - 20 < bitmap->height) {
        bitmap->height =
            (short)client_rect.bottom - (short)client_rect.top - 20;
        bitmap = splash;
        bitmap->rect.bottom = bitmap->height + bitmap->rect.top;
    }

    if (client_rect.right - client_rect.left - 20 < splash->width) {
        splash->width =
            (short)client_rect.right - (short)client_rect.left - 20;
        splash->rect.right =
            splash->width + splash->rect.left;
    }
}

#pragma optimize("", on)
