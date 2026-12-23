// Prepare the hunting dialog and repaint its background.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "../app/main.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "hunting.h"
#include "../app/oregon.h"
#include "../app/gendlg.h"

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

// Painting replaces the scene bitmap owned by the dialog. The caller
// separately restores the sprites on the persistent rendering DC.
void PaintHuntDlg(HWND hDlg)
{
    Hunt* hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
    PAINTSTRUCT ps;
    HDC hDC = BeginPaint(hDlg, &ps);
    Image* background;

    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (hunting->background != 0) {
        delete hunting->background;
    }

    background = new Image(
        Main::hSuppInst,
        HUNT_BACK_WIDTH,
        HUNT_BACK_HEIGHT,
        (LPCSTR)(hunting->background_frame + hunting->hunt_background));
    hunting->background = background;
    background->DrawImage(hDC, HUNT_BACK_X, HUNT_BACK_Y);
    hunting->start_animation = 1;
    EndPaint(hDlg, &ps);
}
