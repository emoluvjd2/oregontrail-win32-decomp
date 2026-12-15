#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "application_runtime_lifecycle.h"

LRESULT CALLBACK WndProc(HWND hWnd, UINT iMessage, WPARAM wParam, LPARAM lParam);

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Choose the edition's icon and reserve space in each window for the
// object pointer that WndProc stores during creation.
void MainWindow::Register()
{
    WNDCLASSA wndclass;
    HINSTANCE instance = Main::hInstance;

    wndclass.style = CS_BYTEALIGNWINDOW;
    wndclass.lpfnWndProc = WndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = sizeof(Window*);
    wndclass.hInstance = instance;

    if (Main::cdROMversion != 0) {
        wndclass.hIcon = LoadIconA(instance, MAKEINTRESOURCE(0x03e8));
    } else {
        wndclass.hIcon = LoadIconA(instance, MAKEINTRESOURCE(0x03e9));
    }

    wndclass.hCursor = LoadCursor(NULL, IDC_ARROW);
    wndclass.hbrBackground = 0;
    wndclass.lpszMenuName = "MAINMENU";
    wndclass.lpszClassName = szClassName;

    if (RegisterClassA(&wndclass) == 0) {
        FatalAppExitA(0, OT_TEXT_WINDOW_CLASS);
    }
}

#pragma optimize("", on)
