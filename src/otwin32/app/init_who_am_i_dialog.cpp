#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "whoami.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "gendlg.h"
#include "main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovery source must be compiled with 32-bit MSVC."
#endif

#include "../trail/usergame.h"

#pragma comment(lib, "user32.lib")
#pragma intrinsic(memset)

#pragma optimize("s", off)
#pragma optimize("t", on)

// WHOAMI.CPP, lines 269-341.
// Select the first occupation and fill in the four companion names.
// Limit all five names to 14 characters and focus the leader field.
void InitWhoAmIDlg(HWND hDlg)
{
    RECT parentRect;
    char text[100];
    int dlgXUnit;
    int dlgYUnit;
    int i;

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    POINT pt;
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(
        hDlg,
        0,
        pt.x,
        pt.y,
        (parentRect.right - parentRect.left) - 20,
        (parentRect.bottom - parentRect.top) - 20,
        SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    for (i = 0x514; i <= 0x517; ++i) {
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    }
    for (i = 0; i < 8; ++i) {
        MapDlgControl(hDlg, i + kFirstOccupation, dlgXUnit, dlgYUnit);
    }
    for (i = 0; i < 5; ++i) {
        MapDlgControl(hDlg, i + kLeaderName, dlgXUnit, dlgYUnit);
    }
    MapDlgControl(hDlg, kInfo, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

    for (i = 0; i < 8; ++i) {
        memset(text, 0, sizeof(text));
        LoadStringA(Main::hInstance, i + 0xa0, text, sizeof(text));
        SetWindowTextA(GetDlgItem(hDlg, i + kFirstOccupation), text);
    }

    SendMessageA(GetDlgItem(hDlg, kFirstOccupation), BM_SETCHECK, BST_CHECKED, 0);

    for (i = 1; i < 5; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLeaderName), CUserGame::usergame->GetName(i));
    }
    for (i = 0; i < 5; ++i) {
        PostMessageA(GetDlgItem(hDlg, i + kLeaderName), EM_LIMITTEXT, 14, 0);
    }

    WhoAmIDlgInfo* dlgInfo = new WhoAmIDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    dlgInfo->explainUp.LoadRes(Main::hInstance, 0x2808);
    dlgInfo->explainDown.LoadRes(Main::hInstance, 0x2809);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hInstance, 0x519);

    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, kInfo, dlgInfo->explainUp.width, dlgInfo->explainUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, kLeaderName));
}

#pragma optimize("", on)
