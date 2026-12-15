#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "application_runtime_lifecycle.h"

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

static inline Window* GetPointer(HWND hWnd)
{
    return (Window*)GetWindowLongA(hWnd, 0);
}

static inline void SetPointer(HWND hWnd, Window* pWindow)
{
    SetWindowLongA(hWnd, 0, (LONG)pWindow);
}

// OREGON.CPP, lines 2249-2285.
// WM_CREATE supplies the Window object. Store it for later messages
// and let Windows handle messages that arrive before creation.
LRESULT CALLBACK WndProc(HWND hWnd, UINT iMessage, WPARAM wParam, LPARAM lParam)
{
    Window* pWindow = GetPointer(hWnd);
    if (pWindow == 0) {
        if (iMessage == WM_CREATE) {
            LPCREATESTRUCT lpcs = (LPCREATESTRUCT)lParam;
            pWindow = static_cast<Window*>(lpcs->lpCreateParams);
            SetPointer(hWnd, pWindow);
            return pWindow->LocalWndProc(iMessage, wParam, lParam);
        }
        return DefWindowProcA(hWnd, iMessage, wParam, lParam);
    }
    return pWindow->LocalWndProc(iMessage, wParam, lParam);
}

#pragma optimize("", on)
