#include "../app/main.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "rafting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"

// Attach the rafting state to the dialog for later messages (Win16 29:1ba0).
// The first paint sets start_animation after drawing the background.
void InitRaftDlg(HWND hDlg)
{
    RECT parentRect;
    Rafting* rafting;
    int frame_left;
    int frame_top;

    GetClientRect(GetParent(hDlg), &parentRect);
    GetDialogBaseUnits();
    GetDialogBaseUnits();
    frame_left = parentRect.left + 10;
    frame_top = parentRect.top + 10;
    SetWindowPos(
        hDlg,
        0,
        frame_left,
        frame_top,
        (parentRect.right - parentRect.left) - 20,
        (parentRect.bottom - parentRect.top) - 20,
        SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    rafting = new Rafting;

    if (rafting == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_RAFT_ALLOC,
            "InitRaftDlg",
            0);
        PostQuitMessage(0);
    } else {
        rafting->start_animation = 0;
        timeBeginPeriod(RAFT_TIMER_MS);
        rafting->raftDC = GetDC(hDlg);
        SelectPalette(rafting->raftDC, Main::hPal, 0);
        RealizePalette(rafting->raftDC);
        rafting->animate = 1;
        rafting->raft_done = 0;
        SetWindowLongA(hDlg, DWL_USER, (LONG)rafting);
    }
}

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
