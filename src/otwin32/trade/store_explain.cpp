// Store explanation dialog in STORE.CPP.
#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../app/main.h"
#include "../app/gendlg.h"
#include "../audio/playback.h"
#include "store.h"
#include "store_explain.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

enum StoreExplainResource {
    kOK = 300,
    kPlay = 306,
    kStop = 307
};

typedef char StoreExDialogLayout[
    offsetof(StoreExDlgInfo, stopUp) == 0x50 &&
    offsetof(StoreExDlgInfo, okUp) == 0xa0 &&
    sizeof(StoreExDlgInfo) == 0xf0 ? 1 : -1];

// Show Matt's store instructions in a modeless window. The Play and
// Stop buttons control the recorded explanation while the text stays up.
BOOL CALLBACK StoreExplainDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect;
    POINT centerPt;
    HDC dc;
    StoreExDlgInfo* dlgInfo;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo = (StoreExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            CloseMCI();
        }
        return TRUE;
    }

    case WM_ERASEBKGND: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        dc = (HDC)wParam;
        SelectPalette(dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(dc);
        GetClientRect(hDlg, &dlgRect);
        FillRect(dc, &dlgRect, Main::hBackBrush);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (StoreExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kOK) {
                dlgInfo->okUp.Display(dis->hDC);
            } else if (wParam == kPlay) {
                dlgInfo->playUp.Display(dis->hDC);
            } else if (wParam == kStop) {
                dlgInfo->stopUp.Display(dis->hDC);
            }
            break;

        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                if (wParam == kOK) {
                    dlgInfo->okDown.Display(dis->hDC);
                }
                if (wParam == kPlay) {
                    dlgInfo->playDown.Display(dis->hDC);
                }
                if (wParam == kStop) {
                    dlgInfo->stopDown.Display(dis->hDC);
                }
            } else {
                if (wParam == kOK) {
                    dlgInfo->okUp.Display(dis->hDC);
                }
                if (wParam == kPlay) {
                    dlgInfo->playUp.Display(dis->hDC);
                }
                if (wParam == kStop) {
                    dlgInfo->stopUp.Display(dis->hDC);
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalChild1 = hDlg;

        // dlgXUnit and dlgYUnit convert dialog coordinates to screen pixels.
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        MapDlgControl(hDlg, kStoreText1, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kStoreText2, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kStoreText3, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kStoreText4, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kOK, dlgXUnit, dlgYUnit);

        dlgInfo = new StoreExDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "StoreExDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }

        if (Main::cdROMversion != 0) {
            dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
            dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
            dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
            dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
            ResizeControl(hDlg, kPlay, dlgInfo->playUp.width, dlgInfo->playUp.height);
            ResizeControl(hDlg, kStop, dlgInfo->stopUp.width, dlgInfo->stopUp.height);
        }

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        ResizeControl(hDlg, kOK, dlgInfo->okUp.width, dlgInfo->okUp.height);

        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        SetFocus(GetDlgItem(hDlg, kOK));
        SendMessageA(hDlg, DM_SETDEFID, kOK, 0);
        return FALSE;
    }

    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case kOK:
            DestroyWindow(hDlg);
            Main::hNonModalChild1 = 0;
            break;

        case kPlay:
            if (Main::soundOn != 0) {
                OpenMCI(hDlg, "matthelp.wav");
                PlayMCI();
            }
            break;

        case kStop:
            if (Main::soundOn != 0) {
                StopMCI();
            }
            break;
        }
        return TRUE;
    }

    case WM_CTLCOLORSTATIC: {
        dc = (HDC)wParam;
        SelectPalette(dc, Main::hPal, 0);
        RealizePalette(dc);
        SelectObject(dc, Main::hSmallFont);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(0, 0, 0));
        return (BOOL)Main::hBackBrush;
    }

    case kMenuOpen:
    case kAppInactive:
        if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            StopMCI();
        }
        return TRUE;

    case kSoundOff:
        if (Main::cdROMversion != 0) {
            StopMCI();
        }
        return TRUE;

    default:
        return FALSE;
    }
}

#pragma optimize("", on)
