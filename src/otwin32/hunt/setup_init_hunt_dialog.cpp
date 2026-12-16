#include "../app/main.h"
// HUNTING.CPP (Win16 28:4395).

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include <windows.h>
#include <mmsystem.h>

#include "hunt_dialog_view.h"
#include "hunt_resources.h"
#include "../app/oregon.h"

void MapDlgControl(HWND hParent, int childID, int dlgXUnit, int dlgYUnit);

void ResizeControl(HWND hDlg, int childID, int width, int height);

// Prepare both button states and the palette before the animation loop
// uses the device context stored with this dialog.
void InitHuntDlg(HWND hDlg)
{
    HCURSOR hCurCursor;
    RECT parentRect;
    int dialog_x;
    int dialog_y;
    Hunt* hunting;

    hCurCursor = SetCursor(LoadCursorA(0, IDC_WAIT));
    GetClientRect(GetParent(hDlg), &parentRect);

    unsigned int dlgXUnit = LOWORD(GetDialogBaseUnits());
    unsigned int dlgYUnit = HIWORD(GetDialogBaseUnits());

    dialog_x = parentRect.left + 10;
    dialog_y = parentRect.top + 10;

    SetWindowPos(hDlg, 0, dialog_x, dialog_y, parentRect.right - parentRect.left - 20,
                 parentRect.bottom - parentRect.top - 20, SWP_NOZORDER);

    GetClientRect(hDlg, &parentRect);

    MapDlgControl(hDlg, HUNT_MOVE_ID, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, HUNT_STOP_ID, dlgXUnit, dlgYUnit);
    hunting = new Hunt;

    if (hunting == 0)
    {
        MessageBoxA(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC,
                    "InitHuntDlg", 0);
        PostQuitMessage(0);
        return;
    }

    hunting->moveBtnUp.LoadRes(Main::hInstance, HUNT_MOVE_UP);
    hunting->moveBtnDown.LoadRes(Main::hInstance, HUNT_MOVE_DOWN);
    hunting->stopBtnUp.LoadRes(Main::hInstance, HUNT_STOP_UP);
    hunting->stopBtnDown.LoadRes(Main::hInstance, HUNT_STOP_DOWN);
    // Animation is allowed immediately, but the loop waits for the
    // first background paint to set start_animation.
    hunting->start_animation = 0;
    hunting->animate = 1;
    // Request 15 ms timer resolution for this round. Destroying the
    // dialog releases the request and the saved device context.
    timeBeginPeriod(HUNT_TIMER_RESOLUTION);
    hunting->huntDC = GetDC(hDlg);
    SelectPalette(hunting->huntDC, Main::hPal, 0);
    RealizePalette(hunting->huntDC);

    hunting->hunt_done = 0;
    SetWindowLongA(hDlg, DWL_USER, (LONG)hunting);

    ResizeControl(hDlg, HUNT_MOVE_ID,
                  hunting->moveBtnUp.width, hunting->moveBtnUp.height);
    ResizeControl(hDlg, HUNT_STOP_ID,
                  hunting->stopBtnUp.width, hunting->stopBtnUp.height);

    SetCursor(hCurCursor);
}
