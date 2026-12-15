#include "../app/main.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "rafting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

#pragma optimize("a", on)
// Repaint the river at the course origin (Win16 29:1cbe).
// The dialog draws the moving sprites in a separate pass.
void PaintRaftDlg(HWND hDlg, Rafting* rafting)
{
    PAINTSTRUCT ps;
    HDC hDC;

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    rafting->background->DrawImage(hDC, raft_back_x, raft_back_y);
    rafting->start_animation = 1;
    EndPaint(hDlg, &ps);
}
#pragma optimize("a", off)
