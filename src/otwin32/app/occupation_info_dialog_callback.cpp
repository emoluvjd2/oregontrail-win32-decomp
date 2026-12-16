// Modeless occupation reference window on the party setup screen.
#include "main.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "gendlg.h"
#include "whoami.h"
#include "application_messages.h"

#define kIntro            1350
#define kJobHeading       1351
#define kCashHeading      1352
#define kAdvantageHeading 1353
#define kBonusHeading     1354
#define kFirstJob         1360
#define kLastJob          1367
#define kFirstCash        1370
#define kLastCash         1377
#define kFirstAdvantage   1380
#define kLastAdvantage    1387
#define kFirstBonus       1390
#define kLastBonus        1397

// The callback owns both images. VC4 unwinds them in reverse construction order.
struct WhoAmIExDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};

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
        PostMessageA(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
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
        for (i = kIntro; i <= kBonusHeading; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstJob; i <= kLastJob; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstCash; i <= kLastCash; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstAdvantage; i <= kLastAdvantage; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstBonus; i <= kLastBonus; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // The first amount supplies the currency symbol for the column.
        memset(text, 0, sizeof(text));
        text[0] = '$';
        _itoa(1600, text + 1, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash), text);
        memset(text, 0, sizeof(text));
        _itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 1), text);
        memset(text, 0, sizeof(text));
        _itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 2), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 3), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 4), text);
        memset(text, 0, sizeof(text));
        _itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 5), text);
        memset(text, 0, sizeof(text));
        _itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 6), text);
        memset(text, 0, sizeof(text));
        _itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kLastCash), text);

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
        // Leave the introductory text in the smaller face.
        SelectObject(hDC, (id == kJobHeading || id == kCashHeading ||
                           id == kAdvantageHeading || id == kBonusHeading)
            ? Main::hFont : Main::hSmallFont);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        return (LONG)Main::hBackBrush;
    }
    return 0;
}
