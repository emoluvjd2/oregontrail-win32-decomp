#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "application_runtime_lifecycle.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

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
