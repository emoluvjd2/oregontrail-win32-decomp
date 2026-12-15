#include "../app/main.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "rafting.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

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
        timeBeginPeriod(15);
        rafting->raftDC = GetDC(hDlg);
        SelectPalette(rafting->raftDC, Main::hPal, 0);
        RealizePalette(rafting->raftDC);
        rafting->animate = 1;
        rafting->raft_done = 0;
        SetWindowLongA(hDlg, DWL_USER, (LONG)rafting);
    }
}

#pragma optimize("", on)
