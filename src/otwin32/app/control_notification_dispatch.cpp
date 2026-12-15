#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "application_runtime_lifecycle.h"
#include "oregon.h"


#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP, lines 1610-1641.
// Post the requested editing command to the current edit control if its
// window still exists.
int MainWindow::ProcessEditMenu(
    unsigned int menuItem,
    unsigned int lParam)
{
    if (IsWindow(hEditBox) == 0) {
        return 0;
    }

    switch (LOWORD(menuItem)) {
    case IDM_UNDO:
        PostMessageA(hEditBox, EM_UNDO, 0, 0);
        return 0;

    case IDM_CUT:
        PostMessageA(hEditBox, WM_CUT, 0, 0);
        return 0;

    case IDM_COPY:
        PostMessageA(hEditBox, WM_COPY, 0, 0);
        return 0;

    case IDM_PASTE:
        PostMessageA(hEditBox, WM_PASTE, 0, 0);
        return 0;

    case IDM_DELETE:
        PostMessageA(hEditBox, WM_CLEAR, 0, 0);
        break;
    }

    return 0;
}

#pragma optimize("", on)
