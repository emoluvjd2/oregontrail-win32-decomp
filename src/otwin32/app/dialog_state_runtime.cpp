#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "application_runtime_lifecycle.h"

// Product-owned dialog transition methods recovered from Oregon32.exe.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

typedef void* HWND_00403410;

#pragma comment(lib, "user32.lib")

// Canonical product-tree owner for the original busy-cursor state at
// DAT_00439100. Other promoted users can bind to this storage as they leave
// exact/recovery scaffolding.

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma code_seg(".text")

// Tears down the active game dialog while selecting the transition cursor.
void MainWindow::CleanupChildren()
{
    int state = appState;

    if (state == kDeathState || state == kScoreState) {
        CheckLogSave();
    }

    Main::working = 1;
    SetCursor(LoadCursor(NULL, IDC_WAIT));

    if (IsWindow(Main::hNonModalDlg) != 0) {
        DestroyWindow(Main::hNonModalDlg);
        Main::hNonModalDlg = 0;
    }
}

#pragma code_seg()
#pragma optimize("", on)
