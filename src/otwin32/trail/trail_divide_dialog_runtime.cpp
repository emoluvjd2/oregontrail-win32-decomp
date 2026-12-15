// TRVDLG.CPP. The two roads and the Barlow toll.
#define WINVER 0x030a
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../app/main.h"
#include "usergame.h"
#include "../app/gendlg.h"
#include <string.h>
#include <windows.h>
#include "landmark.h"

#pragma intrinsic(memset)
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

struct RouteDlgInfo {
    short* which;
    DIBObj route1UpDIB;
    DIBObj route1DownDIB;
    DIBObj route2UpDIB;
    DIBObj route2DownDIB;
};

typedef char RouteDlgInfoSizeCheck[sizeof(RouteDlgInfo) == 0xa4 ? 1 : -1];

static char tollMessage[] =
    OT_TEXT_TOLL_COST;
static char kTooExpensive[] = "Too Expensive";

enum {
    kPrimaryRoute = 0x1132,
    kAlternateRoute = 0x1135,
    kFirstControl = 0x1130,
    kLastControl = 0x1136
};

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVDLG.CPP (Win16 21:0000).
// The caller passes the fork number in *which to select the artwork.
// Return the player's choice through that same word (0 or 1).
LRESULT CALLBACK ChooseRouteDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    HDC hDC;
    int i;
    RouteDlgInfo* dlgInfo;
    CLandmark* route;
    DRAWITEMSTRUCT* dis;
    PAINTSTRUCT ps;
    RECT rect;
    RECT parentRect;
    RECT dlgRect;
    POINT centerPt;
    int dlgXUnit, dlgYUnit;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo = (RouteDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return TRUE;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return TRUE;
    }

    case WM_ERASEBKGND: {
        hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RouteDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kPrimaryRoute) {
                hDC = dis->hDC;
                dlgInfo->route1UpDIB.Display(hDC);
                return TRUE;
            }
            hDC = dis->hDC;
            dlgInfo->route2UpDIB.Display(hDC);
            return TRUE;

        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                if (wParam == kPrimaryRoute) {
                    hDC = dis->hDC;
                    dlgInfo->route1DownDIB.Display(hDC);
                    return TRUE;
                }
                hDC = dis->hDC;
                dlgInfo->route2DownDIB.Display(hDC);
                return TRUE;
            }

            if (wParam == kPrimaryRoute) {
                hDC = dis->hDC;
                dlgInfo->route1UpDIB.Display(hDC);
                return TRUE;
            }
            hDC = dis->hDC;
            dlgInfo->route2UpDIB.Display(hDC);
            return TRUE;

        default:
            return TRUE;
        }
    }

    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left +
            (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top +
            (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        dlgInfo = new RouteDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", 0);
            PostQuitMessage(0);
        }

        i = kFirstControl;
        do {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
            ++i;
        } while (i <= kLastControl);

        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->which = (short*)lParam;
        if (*dlgInfo->which < 3) {
            dlgInfo->route1UpDIB.LoadRes(Main::hInstance, 0x281b);
            dlgInfo->route1DownDIB.LoadRes(Main::hInstance, 0x281c);
            dlgInfo->route2UpDIB.LoadRes(Main::hInstance, 0x281d);
            dlgInfo->route2DownDIB.LoadRes(Main::hInstance, 0x281e);
        } else {
            dlgInfo->route1UpDIB.LoadRes(Main::hInstance, 0x281f);
            dlgInfo->route1DownDIB.LoadRes(Main::hInstance, 0x2820);
            dlgInfo->route2UpDIB.LoadRes(Main::hInstance, 0x2821);
            dlgInfo->route2DownDIB.LoadRes(Main::hInstance, 0x2822);
        }

        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(
            hDlg,
            kPrimaryRoute,
            dlgInfo->route1UpDIB.width,
            dlgInfo->route1UpDIB.height);
        ResizeControl(
            hDlg,
            kAlternateRoute,
            dlgInfo->route2UpDIB.width,
            dlgInfo->route2UpDIB.height);
        return FALSE;
    }

    case WM_COMMAND: {
        dlgInfo = (RouteDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kPrimaryRoute: {
            *dlgInfo->which = 0;
            route = CLandmark::landmark;
            if (route->nextlandmark == 0x11) {
                long cash = CUserGame::usergame->GetMoney();

                // The Barlow Road costs five dollars. Leave the dialog open if
                // the wagon cannot pay so the player can choose the river.
                if (cash < 500) {
                    MessageBoxA(hDlg, tollMessage, kTooExpensive, 0);
                    return TRUE;
                }
                CUserGame::usergame->SetMoney(cash - 500);
                EndDialog(hDlg, 1);
                return TRUE;
            }
            EndDialog(hDlg, 1);
            return TRUE;
        }

        case kAlternateRoute:
            *dlgInfo->which = 1;
            EndDialog(hDlg, 1);
            return TRUE;

        default:
            return TRUE;
        }
    }

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        SelectObject(hDC, Main::hFont);
        return (long)Main::hBackBrush;
    }
    }

    return FALSE;
}

#pragma optimize("", on)
