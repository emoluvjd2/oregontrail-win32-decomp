// Save confirmation shown before leaving an unsaved game (0x00402d50).

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "save_game_confirmation.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP (Win16 34:0b7e).
int __stdcall CheckGameSaveDlgProc(
    void* hDlg,
    unsigned int iMsg,
    unsigned int wParam,
    long lParam)
{
    RECT dialog_rect;
    RECT desktop_rect;
    int desktop_center_x;
    int desktop_center_y;
    int command;
    int control_id;

    switch (iMsg) {
    case WM_INITDIALOG:
        GetWindowRect(hDlg, &dialog_rect);
        GetWindowRect(GetDesktopWindow(), &desktop_rect);

        desktop_center_x =
            desktop_rect.left +
            ((desktop_rect.right - desktop_rect.left) / 2);
        desktop_center_y =
            desktop_rect.top +
            ((desktop_rect.bottom - desktop_rect.top) / 2);

        SetWindowPos(
            hDlg,
            0,
            desktop_center_x -
                ((dialog_rect.right - dialog_rect.left) / 2),
            desktop_center_y -
                ((dialog_rect.bottom - dialog_rect.top) / 2),
            dialog_rect.right - dialog_rect.left,
            dialog_rect.bottom - dialog_rect.top,
            SWP_NOZORDER);
        SetFocus(GetDlgItem(hDlg, BTN_YES));
        return 0;

    case WM_COMMAND:
        // Match on the button ID but give the caller the entire command.
        command = static_cast<int>(wParam);
        control_id = static_cast<unsigned short>(command);
        switch (control_id) {
        case BTN_CANCEL:
            EndDialog(hDlg, command);
            return 1;

        case BTN_YES:
        case BTN_NO:
            EndDialog(hDlg, command);
            return 1;
        }
        return 0;

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        return (BOOL)GetStockObject(WHITE_BRUSH);
    }

    return 0;
}

#pragma optimize("", on)
