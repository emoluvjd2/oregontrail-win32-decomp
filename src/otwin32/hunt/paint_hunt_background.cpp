#include "../app/main.h"
// HUNTING.CPP (Win16 28:455d). Rebuild the background on WM_PAINT.

#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "hunt_dialog_view.h"
#include "hunt_resources.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"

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
