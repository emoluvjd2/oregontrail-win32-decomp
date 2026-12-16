// TRADE.CPP
#include "../app/main.h"
#include <windows.h>
#include "../app/oregon.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../app/gendlg.h"
#include "trdmodel.h"
#include "../trail/usergame.h"
#include <stdlib.h>
#include <string.h>

enum { kTraderFigure = 4721, kTradeBalloon = 4722, kTraderText = 25850 };

enum TradeControl {
    kQuantity = 25821,
    kFirstItem = 25825,
    kLastItem = 25832
};

struct TradeDudeDlgInfo {
    DIBObj balloon;
    DIBObj figure;
    int* tradeDone;
    DIBObj yesUp;
    DIBObj yesDown;
    DIBObj noUp;
    DIBObj noDown;
    DIBObj okUp;
    DIBObj okDown;
};

struct TradeDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj cancelUp;
    DIBObj cancelDown;
    int* tradeDone;
};

static int lastTradeItem = -1;

// TRADE.CPP (Win16 20:0000).
// Show the trader's reply. On entry tradeDone says whether an offer
// is available. On return it says whether the player accepted it.
LRESULT CALLBACK TradeDudeDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    RECT rect;
    RECT newRect;
    RECT parentRect;
    POINT centerPt;
    RECT dlgRect;
    TradeDudeDlgInfo* dlgInfo;
    HDC hDC;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo = (TradeDudeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Trade Dialog", &dlgRect);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        return TRUE;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        dlgInfo = (TradeDudeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dlgInfo->figure.Display(hDC);
        dlgInfo->balloon.Display(hDC);
        EndPaint(hDlg, &ps);

        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return TRUE;
    }

    case WM_ERASEBKGND: {
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (TradeDudeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        RealizePalette(dis->hDC);
        SelectPalette(dis->hDC, Main::hPal, FALSE);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                return TRUE;
            case BTN_YES:
                dlgInfo->yesUp.Display(dis->hDC);
                return TRUE;
            case BTN_NO:
                dlgInfo->noUp.Display(dis->hDC);
                return TRUE;
            }
            return TRUE;

        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    return TRUE;
                case BTN_YES:
                    dlgInfo->yesDown.Display(dis->hDC);
                    return TRUE;
                case BTN_NO:
                    dlgInfo->noDown.Display(dis->hDC);
                    return TRUE;
                }
                return TRUE;
            }

            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                return TRUE;
            case BTN_YES:
                dlgInfo->yesUp.Display(dis->hDC);
                return TRUE;
            case BTN_NO:
                dlgInfo->noUp.Display(dis->hDC);
                return TRUE;
            }
        }
        return TRUE;
    }

    case WM_INITDIALOG: {
        int dlgXUnit, dlgYUnit;
        int* tradeDone;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Trade Dialog", &newRect)) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = parentRect.left +
                (parentRect.right - parentRect.left) / 2;
            centerPt.y = parentRect.top +
                (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(
                hDlg, 0,
                centerPt.x + (dlgRect.left - dlgRect.right) / 2,
                centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        } else {
            SetWindowPos(
                hDlg, 0, newRect.left, newRect.top,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        }

        MapDlgControl(hDlg, kTraderText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        SetWindowTextA(GetDlgItem(hDlg, kTraderText), GetTraderText());

        dlgInfo = new TradeDudeDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_LOCAL_ALLOC,
                "TradeDudeDlgProc",
                0);
            PostQuitMessage(0);
            return FALSE;
        }

        dlgInfo->balloon.LoadRes(Main::hSuppInst, kTradeBalloon);
        dlgInfo->figure.LoadRes(Main::hSuppInst, kTraderFigure);
        dlgInfo->figure.LoadDIB(Main::hSuppInst, (unsigned short)GetTraderBMP(), 0, 0, 0, 0);

        // Keep the caller's flag in the dialog state for the button handler.
        tradeDone = (int*)lParam;
        dlgInfo->tradeDone = tradeDone;
        if (*tradeDone != 0) {
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_HIDE);
        } else {
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_SHOW);
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        }

        dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
        dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
        dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
        dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(hDlg, BTN_YES, dlgInfo->yesUp.width, dlgInfo->yesUp.height);
        ResizeControl(hDlg, BTN_NO, dlgInfo->noUp.width, dlgInfo->noUp.height);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        return FALSE;
    }

    case WM_COMMAND: {
        dlgInfo = (TradeDudeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case BTN_OK:
        case BTN_NO:
            *dlgInfo->tradeDone = FALSE;
            EndDialog(hDlg, 1);
            break;
        case BTN_YES:
            DoTrade();
            *dlgInfo->tradeDone = TRUE;
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (LONG)Main::hBackBrush;
    }

    default:
        return FALSE;
    }
}

void InitTradeDlg(HWND hDlg, int* tradeDone);
int HandleTrade(HWND hDlg, short* itemSelected, short* qty);

// TRADE.CPP (Win16 20:0836).
// Let the player request a supply and quantity. The trader's second
// dialog handles the offer. Cancelling here clears the caller's result.
LRESULT CALLBACK TradeDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    short item;
    TradeDlgInfo* dlgInfo;

    switch (iMsg) {
    case WM_DESTROY: {
        RECT dlgRect;

        GetWindowRect(hDlg, &dlgRect);
        dlgInfo = (TradeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        SaveLastDlgLoc("Trade Dialog", &dlgRect);
        return TRUE;
    }

    case WM_ERASEBKGND: {
        RECT rect;
        HDC hDC;

        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        // dis supplies the drawing context and button state for this repaint.
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (TradeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;

        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        SetWindowLongA(hDlg, DWL_USER, lParam);
        InitTradeDlg(hDlg, (int*)lParam);
        return FALSE;

    case WM_COMMAND: {
        short qty;

        dlgInfo = (TradeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case BTN_OK:
            dlgInfo = (TradeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
            if (HandleTrade(hDlg, &item, &qty)) {
                EndDialog(hDlg, 1);
            }
            break;
        case BTN_CANCEL:
            *dlgInfo->tradeDone = FALSE;
            EndDialog(hDlg, 1);
            break;
        case kQuantity:
            if (HIWORD(wParam) == EN_UPDATE) {
                FilterChars(hDlg, kQuantity);
            }
            break;
        default:
            if (LOWORD(wParam) >= kFirstItem &&
                LOWORD(wParam) <= kLastItem) {
                SetFocus(GetDlgItem(hDlg, kQuantity));
            }
            break;
        }
        return TRUE;
    }

    case WM_CTLCOLOREDIT:
        return (LONG)Main::hEditBrush;

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        return (LONG)Main::hBackBrush;
    }

    default:
        return FALSE;
    }
}

// Fill in current supplies and save the caller's result pointer with
// the button artwork in DWL_USER for later dialog messages.
void InitTradeDlg(HWND hDlg, int* tradeDone)
{
    int dlgXUnit, dlgYUnit;
    RECT dlgRect;
    RECT newRect;
    RECT parentRect;
    POINT centerPt;
    char text[100];
    int i;
    TradeDlgInfo* dlgInfo;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);

    // A saved position supplies only the upper left corner. Keep the
    // size calculated from the current dialog units in either case.
    if (!GetLastDlgLoc("Trade Dialog", &newRect)) {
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
    } else {
        SetWindowPos(
            hDlg,
            0,
            newRect.left,
            newRect.top,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);
    }

    for (i = 0x64dc; i <= 0x64f0; ++i) {
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    }
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

    // The eight choices run from oxen to money. The counts use a
    // different order, with oxen between food and money.
    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x385, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, kFirstItem), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetOxen(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64ef), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x387, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, 0x64e2), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetClothing(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64e9), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x389, text, sizeof(text));
    CharLowerA(text);
    SetWindowTextA(GetDlgItem(hDlg, 0x64e3), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetBullets(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64ea), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x38b, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, 0x64e4), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetWheels(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64eb), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x38d, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, 0x64e5), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetAxles(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64ec), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 0x38f, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, 0x64e6), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetTongues(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64ed), text);

    // Combine fresh and preserved food into one tradable quantity.
    LoadStringA(Main::hInstance, 0x391, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, 0x64e7), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetTotalFood(), text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64ee), text);

    // The wagon account stores cents. The trader deals in whole dollars.
    strcpy(text, "money (in dollars)");
    SetWindowTextA(GetDlgItem(hDlg, kLastItem), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetMoney() / 100, text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 0x64f0), text);

    // Remember the choice as a zero-based index. The radio buttons
    // occupy consecutive control IDs starting at kFirstItem.
    if (lastTradeItem > -1 && lastTradeItem < 8) {
        SendMessageA(GetDlgItem(hDlg, lastTradeItem + kFirstItem), BM_SETCHECK, BST_CHECKED, 0);
    }
    PostMessageA(GetDlgItem(hDlg, kQuantity), EM_LIMITTEXT, 4, 0);

    dlgInfo = new TradeDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_LOCAL_ALLOC,
            "TradeDudeDlgProc",
            0);
        PostQuitMessage(0);
        return;
    }

    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    // The offer and reply dialogs share the caller's completion flag.
    dlgInfo->tradeDone = tradeDone;
    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, kQuantity));
    SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
}

// Return whether the request dialog should close. A zero quantity closes
// it without making an offer. A positive quantity needs an item selection.
int HandleTrade(HWND hDlg, short* itemSelected, short* qty)
{
    char text[8];
    TradeDlgInfo* dlgInfo;
    int item;

    dlgInfo = (TradeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

    GetWindowTextA(GetDlgItem(hDlg, kQuantity), text, 5);
    *qty = static_cast<short>(atoi(text));

    // The eight consecutive radio button IDs follow the supply list order.
    item = 0;
    while (!SendMessageA(GetDlgItem(hDlg, kFirstItem + item), BM_GETCHECK, 0, 0)) {
        ++item;
        if (item >= 8) {
            break;
        }
    }

    if (item < 8) {
        *itemSelected = static_cast<short>(item);
        lastTradeItem = item;
    } else {
        *itemSelected = -1;
    }

    if (*qty > 0) {
        if (*itemSelected != -1) {
            *dlgInfo->tradeDone = SetupTrade(*itemSelected, *qty);

            DialogBoxParamA(
                Main::hInstance,
                MAKEINTRESOURCE(0xfd),
                hDlg,
                (DLGPROC)TradeDudeDlgProc,
                (LPARAM)dlgInfo->tradeDone);

            return TRUE;
        }

        OTMessageBox(
            hDlg,
            OT_TEXT_TRADE_SELECTION,
            "Trading Error",
            0);
        return FALSE;
    }

    return TRUE;
}
