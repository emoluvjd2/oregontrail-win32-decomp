#include "../graphics/dialog_bitmap_ids.h"
#include "../app/main.h"
// Rest dialog and its owner-drawn controls.
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#pragma intrinsic(memset)
#include "../graphics/positioned_bitmap_descriptor_state.h"

#include "../app/gendlg.h"

enum RestControls {
    kRestOk = 300,
    kRestCancel = 301,
    kRestPrompt = 0x1194,
    kRestDays = 0x1195,
    kRestUnit = 0x1196
};

#pragma pack(push, 1)
struct RestDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
    int* daysToRest;
};
#pragma pack(pop)

typedef char RestCancelOffset[
    (unsigned int)&(((RestDlgInfo*)0)->
        cancelDown) == 0x078
        ? 1
        : -1];
typedef char RestDialogSize[
    sizeof(RestDlgInfo) == 0x0a4 ? 1 : -1];

#include "rest_dialog.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVDLG.CPP (Win16 21:15a9).
BOOL CALLBACK RestDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    RECT dlgRect;
    POINT centerPt;
    char text[5];
    RECT parentRect;
    RECT newRect;
    RECT rect;
    PAINTSTRUCT ps;
    DRAWITEMSTRUCT* dis;

    switch (iMsg) {
    case WM_DESTROY:
        GetClientRect(hDlg, &dlgRect);
        InvalidateRect(GetParent(hDlg), &dlgRect, TRUE);
        delete (RestDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Rest Dialog", &dlgRect);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        HDC hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }

    case WM_ERASEBKGND: {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, Main::hBackBrush);
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;
        RestDlgInfo* dlgInfo = (RestDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kRestOk)
                dlgInfo->okUp.Display(dis->hDC);
            else if (wParam == kRestCancel)
                dlgInfo->cancelUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == kRestOk)
                    dlgInfo->okDown.Display(dis->hDC);
                else if (wParam == kRestCancel)
                    dlgInfo->cancelDown.Display(dis->hDC);
            } else {
                if (wParam == kRestOk)
                    dlgInfo->okUp.Display(dis->hDC);
                else if (wParam == kRestCancel)
                    dlgInfo->cancelUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));

        int dlgXUnit = LOWORD(GetDialogBaseUnits());
        int dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Rest Dialog", &newRect)) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
            centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(hDlg, NULL, centerPt.x + (dlgRect.left - dlgRect.right) / 2,
                         centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
                         dlgRect.right - dlgRect.left, dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        } else {
            SetWindowPos(hDlg, NULL, newRect.left, newRect.top,
                         dlgRect.right - dlgRect.left, dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        }

        for (int i = kRestPrompt; i <= kRestUnit; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kRestCancel, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kRestOk, dlgXUnit, dlgYUnit);

        RestDlgInfo* dlgInfo = new RestDlgInfo;
        if (!dlgInfo) {
            // The original reuses this caption from Who Am I.
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WhoAmIDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        ResizeControl(hDlg, kRestCancel, dlgInfo->okUp.width, dlgInfo->okUp.height);
        ResizeControl(hDlg, kRestOk, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
        dlgInfo->daysToRest = (int*)lParam;
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        SendMessageA(hDlg, DM_SETDEFID, kRestOk, 0);
        return FALSE;
    }

    case WM_COMMAND: {
        RestDlgInfo* dlgInfo =
            (RestDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kRestOk: {
            memset(text, 0, sizeof(text));
            GetWindowTextA(GetDlgItem(hDlg, kRestDays), text, sizeof(text));
            *dlgInfo->daysToRest = atoi(text);
            EndDialog(hDlg, TRUE);
            break;
        }
        case kRestCancel:
            *dlgInfo->daysToRest = 0;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }

    case WM_CTLCOLOREDIT:
        return (BOOL)Main::hEditBrush;

    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        SelectObject(hDC, Main::hFont);
        return (BOOL)Main::hBackBrush;
    }
    }
    return FALSE;
}

#pragma optimize("", on)
