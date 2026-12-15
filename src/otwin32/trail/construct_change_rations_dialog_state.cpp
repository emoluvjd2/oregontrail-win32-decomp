// Change Rations dialog. TRVDLG.CPP, Win32 0x41fd20.
#define WINVER 0x030a
#include <windows.h>
#include "../app/main.h"
#include <string.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../app/gendlg.h"

#pragma intrinsic(memset)

static inline const char* PlacementKey()
{
    return "Rations Dialog";
}

#include "rations.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVDLG.CPP (Win16 21:2b33).
BOOL CALLBACK ChangeRationsDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    int i, dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    RationsDlgInfo* dlgInfo;
    RECT rect;
    HDC hDC;
    PAINTSTRUCT ps;
    int id;

    switch (iMsg) {
    case WM_DESTROY:
        dlgInfo = (RationsDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc(PlacementKey(), &dlgRect);
        if (dlgInfo)
            delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_PAINT:
        Main::working = TRUE;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_ERASEBKGND:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, Main::hBackBrush);
        return TRUE;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RationsDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            case kFilling:
                dlgInfo->fillingUpDIB.Display(dis->hDC);
                break;
            case kMeager:
                dlgInfo->meagerUpDIB.Display(dis->hDC);
                break;
            case kBare:
                dlgInfo->bareUpDIB.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                case kFilling:
                    dlgInfo->fillingDownDIB.Display(dis->hDC);
                    break;
                case kMeager:
                    dlgInfo->meagerDownDIB.Display(dis->hDC);
                    break;
                case kBare:
                    dlgInfo->bareDownDIB.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                case kFilling:
                    dlgInfo->fillingUpDIB.Display(dis->hDC);
                    break;
                case kMeager:
                    dlgInfo->meagerUpDIB.Display(dis->hDC);
                    break;
                case kBare:
                    dlgInfo->bareUpDIB.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    }

    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(NULL, IDC_WAIT));

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc(PlacementKey(), &newRect)) {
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

        for (i = kFillingUpDIB; i <= kBareLabel; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        dlgInfo = new RationsDlgInfo;
        if (!dlgInfo) {
            // Both dialogs reuse the Trail Divides caption on allocation failure.
            MessageBoxA(GetParent(hDlg),
                        OT_TEXT_LOCAL_ALLOC_PERIOD,
                        "Trail Divides", MB_OK);
            PostQuitMessage(0);
            // The original falls through to the initialization below.
        }
        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->fillingUpDIB.LoadRes(Main::hInstance, kFillingUpDIB);
        dlgInfo->fillingDownDIB.LoadRes(Main::hInstance, kFillingDownDIB);
        dlgInfo->meagerUpDIB.LoadRes(Main::hInstance, kMeagerUpDIB);
        dlgInfo->meagerDownDIB.LoadRes(Main::hInstance, kMeagerDownDIB);
        dlgInfo->bareUpDIB.LoadRes(Main::hInstance, kBareUpDIB);
        dlgInfo->bareDownDIB.LoadRes(Main::hInstance, kBareDownDIB);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        dlgInfo->which = (int*)lParam;
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        for (i = kFilling; i <= kBare; ++i)
            ResizeControl(hDlg, i, dlgInfo->fillingUpDIB.width, dlgInfo->fillingUpDIB.height);
        ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
        return FALSE;

    case WM_COMMAND:
        dlgInfo = (RationsDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, TRUE);
            break;
        case kFilling:
            *dlgInfo->which = 0;
            EndDialog(hDlg, TRUE);
            break;
        case kMeager:
            *dlgInfo->which = 1;
            EndDialog(hDlg, TRUE);
            break;
        case kBare:
            *dlgInfo->which = 2;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        id = GetWindowLongA((HWND)lParam, GWL_ID);
        if (id == kFillingLabel || id == kMeagerLabel || id == kBareLabel)
            SelectObject(hDC, Main::hSmallFont);
        else
            SelectObject(hDC, Main::hFont);
        return (BOOL)Main::hBackBrush;
    }
    return FALSE;
}

#pragma optimize("", on)
