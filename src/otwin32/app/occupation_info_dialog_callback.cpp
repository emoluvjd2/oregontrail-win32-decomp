// Modeless occupation reference window on the party setup screen.
#include "main.h"
#include <stdlib.h>
#include <string.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include <windows.h>
#include "gendlg.h"
#include "oregon.h"

struct WhoAmIExDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};

enum { kAppActive = 0x467 };

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma optimize("w", on)
#pragma intrinsic(memset)

// WHOAMI.CPP (Win16 14:0bb8).
BOOL CALLBACK WhoAmIExplainDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    HDC hDC;
    RECT dlgRect;
    POINT centerPt;
    RECT parentRect;
    char text[20];
    int dlgXUnit;
    int dlgYUnit;
    int i;
    int id;

    switch (iMsg) {
    case WM_DESTROY: {
        WhoAmIExDlgInfo* dlgInfo;
        dlgInfo = (WhoAmIExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo) {
            delete dlgInfo;
        }
        PostMessageA(Main::hNonModalDlg, kAppActive, 0, 0);
        return 1;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        GetClientRect(hDlg, &dlgRect);
        FillRect(hDC, &dlgRect, Main::hBackBrush);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        WhoAmIExDlgInfo* dlgInfo =
            (WhoAmIExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == BTN_OK) {
                dlgInfo->okUp.Display(dis->hDC);
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == BTN_OK) {
                    dlgInfo->okDown.Display(dis->hDC);
                }
            } else {
                if (wParam == BTN_OK) {
                    dlgInfo->okUp.Display(dis->hDC);
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG: {
        WhoAmIExDlgInfo* dlgInfo;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalChild1 = hDlg;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left, dlgRect.bottom - dlgRect.top, SWP_NOZORDER);

        // The dialog resource groups controls by column.
        for (i = 0x0546; i <= 0x054a; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = 0x0550; i <= 0x0557; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = 0x055a; i <= 0x0561; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = 0x0564; i <= 0x056b; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = 0x056e; i <= 0x0575; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // The first amount supplies the currency symbol for the column.
        memset(text, 0, sizeof(text));
        text[0] = '$';
        _itoa(1600, text + 1, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055a), text);
        memset(text, 0, sizeof(text));
        _itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055b), text);
        memset(text, 0, sizeof(text));
        _itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055c), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055d), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055e), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x055f), text);
        memset(text, 0, sizeof(text));
        _itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x0560), text);
        memset(text, 0, sizeof(text));
        _itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, 0x0561), text);

        dlgInfo = new WhoAmIExDlgInfo;
        if (!dlgInfo) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WhoAmIDlgProc", MB_OK);
            PostQuitMessage(0);
            return 0;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            DestroyWindow(hDlg);
            Main::hNonModalChild1 = 0;
            break;
        }
        return 1;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        id = GetWindowLongA((HWND)lParam, GWL_ID);
        SelectObject(hDC, (id == 0x547 || id == 0x548 || id == 0x549 || id == 0x54a)
            ? Main::hFont : Main::hSmallFont);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        return (LONG)Main::hBackBrush;
    }
    return 0;
}
#pragma optimize("", on)

#include <stddef.h>
// The callback owns both images. VC4 unwinds them in reverse construction order.
typedef char OccupationInfoPressedOffset[
    offsetof(WhoAmIExDlgInfo, okDown) == 0x28 ? 1 : -1];
typedef char OccupationInfoPairSize[
    sizeof(WhoAmIExDlgInfo) == 0x50 ? 1 : -1];
