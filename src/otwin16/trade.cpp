// Let the player request supplies and consider a trade offer.
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"

#include "usergame.h"

#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "log.h"
#include "trvbox.h"
#include "animate.h"
#include "river.h"
#include "travel.h"

// SetupTrade passes the proposed item and quantity to the trade model.
int pascal SetupTrade(short item, short qty);

enum { kTradeOffer = 0x64fa };
static int lastTradeItem = -1;

// The dialog writes through tradeDone when the offer is accepted.
struct TradeDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
    int *tradeDone;
};
// TradeDlgInfo occupies 116 bytes in the Win16 build.

int HandleTrade(HWND hDlg, short *itemSelected, short *qty);
void InitTradeDlg(HWND hDlg, int *tradeDone);

struct TradeDudeDlgInfo {
    DIBObj balloon, figure;
    int *tradeDone;
    DIBObj yesUp, yesDown, noUp, noDown, okUp, okDown;
};
// TradeDudeDlgInfo occupies 228 bytes in the Win16 build.

unsigned int pascal GetTraderBMP();
signed char *pascal GetTraderText();
void pascal DoTrade();

// Show the trader's reply and carry out an accepted exchange.
int far pascal TradeDudeDlgProc(HWND hDlg, unsigned short iMsg,
                                unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;
    HDC hDC;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    PAINTSTRUCT ps;
    TradeDudeDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Trade Dialog", &newRect)) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = CenterX(parentRect);
            centerPt.y = CenterY(parentRect);
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                         centerPt.y - Height(dlgRect) / 2,
                         Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
        } else {
            SetWindowPos(hDlg, 0, newRect.left, newRect.top,
                         Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
        }

        MapDlgControl(hDlg, kTradeOffer, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // SetupTrade has already composed the response.
        SetWindowText(GetDlgItem(hDlg, kTradeOffer), GetTraderText());

        // The speech balloon and portrait come from the supplemental DLL.
        dlgInfo = new TradeDudeDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "TradeDudeDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->balloon.LoadRes(Main::hSuppInst, 0x1272);
        dlgInfo->figure.LoadRes(Main::hSuppInst, 0x1271);
        dlgInfo->figure.LoadDIB(Main::hSuppInst, GetTraderBMP(), 0, 0, 0, 0);
        dlgInfo->tradeDone = (int *)lParam;

        if (*dlgInfo->tradeDone) {
            // The player can accept or refuse this offer.
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_HIDE);
        } else {
            // A refusal from the trader only needs acknowledgement.
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_SHOW);
            SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        }

        // Load all three button images even when some are hidden.
        dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
        dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
        dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
        dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (TradeDudeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Trade Dialog", &dlgRect);
        delete dlgInfo;
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }

    case WM_ERASEBKGND:
        // Paint only the exposed portion of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) == CTLCOLOR_STATIC) {
            SelectObject(wParam, Main::hSmallFont);
            return Main::hBackBrush;
        } else if (HIWORD(lParam) != CTLCOLOR_EDIT) {
            SelectObject(wParam, Main::hFont);
            return Main::hEditBrush;
        }
        // In the Win16 dialog the edit-color request falls through to painting.
    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        dlgInfo = (TradeDudeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->figure.Display(hDC);
        dlgInfo->balloon.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        {
            // The reply dialog realizes the palette before selecting it.
            DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
            dlgInfo = (TradeDudeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
            RealizePalette(dis->hDC);
            SelectPalette(dis->hDC, Main::hPal, FALSE);
            switch (dis->itemAction) {
            case ODA_DRAWENTIRE:
                switch (wParam) {
                case BTN_YES:
                    dlgInfo->yesUp.Display(dis->hDC);
                    break;
                case BTN_NO:
                    dlgInfo->noUp.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
                break;
            case ODA_SELECT:
                if (dis->itemState & ODS_SELECTED) {
                    switch (wParam) {
                    case BTN_YES:
                        dlgInfo->yesDown.Display(dis->hDC);
                        break;
                    case BTN_NO:
                        dlgInfo->noDown.Display(dis->hDC);
                        break;
                    case BTN_OK:
                        dlgInfo->okDown.Display(dis->hDC);
                        break;
                    }
                } else {
                    // Releasing a button restores its raised image.
                    switch (wParam) {
                    case BTN_YES:
                        dlgInfo->yesUp.Display(dis->hDC);
                        break;
                    case BTN_NO:
                        dlgInfo->noUp.Display(dis->hDC);
                        break;
                    case BTN_OK:
                        dlgInfo->okUp.Display(dis->hDC);
                        break;
                    }
                }
                break;
            }
        }
        return TRUE;

    case WM_COMMAND:
        dlgInfo = (TradeDudeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case BTN_YES:
            DoTrade();
            *dlgInfo->tradeDone = TRUE;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_NO:
        case BTN_OK:
            *dlgInfo->tradeDone = FALSE;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

enum TradeControl {
    kTradePrompt = 0x64dc, kQuantity, kItemsLabel, kStockLabel, kNumberLabel,
    kFirstItem, kClothingItem, kBulletsItem, kWheelsItem, kAxlesItem,
    kTonguesItem, kFoodItem, kLastItem,
    kClothingStock, kBulletsStock, kWheelsStock, kAxlesStock,
    kTonguesStock, kFoodStock, kOxenStock, kMoneyStock
};

// Collect the requested item and quantity before showing the trader.
int far pascal TradeDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    TradeDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        SetWindowLong(hDlg, DWL_USER, lParam);
        InitTradeDlg(hDlg, (int *)lParam);
        return FALSE;

    case WM_DESTROY:
        RECT dlgRect;
        GetWindowRect(hDlg, &dlgRect);
        dlgInfo = (TradeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        SaveLastDlgLoc("Trade Dialog", &dlgRect);
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }

    case WM_ERASEBKGND:
        // Fill the update region before the stock fields are redrawn.
        {
            RECT rect;
            Main::working = 1;
            SetCursor(LoadCursor(0, IDC_WAIT));
            SelectPalette(wParam, Main::hPal, FALSE);
            RealizePalette(wParam);
            if (GetUpdateRect(hDlg, &rect, FALSE))
                FillRect(wParam, &rect, Main::hBackBrush);
            Main::working = 0;
            SetCursor(LoadCursor(0, IDC_ARROW));
        }
        return TRUE;

    case WM_CTLCOLOR: {
        // The editable quantity needs an opaque background.
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (HIWORD(lParam) != CTLCOLOR_EDIT) {
            if (id != kTradePrompt &&
                id != kItemsLabel &&
                id != kStockLabel &&
                id != kNumberLabel &&
                id != kQuantity &&
                id != BTN_OK &&
                id != BTN_CANCEL)
                SelectObject(wParam, Main::hSmallFont);
            else
                SelectObject(wParam, Main::hFont);
            return Main::hBackBrush;
        } else
            return Main::hEditBrush;
    }

    case WM_DRAWITEM:
        {
            // The request dialog selects the palette first. The reply
            // dialog above makes these calls in the opposite order.
            DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
            dlgInfo = (TradeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
            SelectPalette(dis->hDC, Main::hPal, 0);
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
                if (dis->itemState & ODS_SELECTED) {
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okDown.Display(dis->hDC);
                        break;
                    case BTN_CANCEL:
                        dlgInfo->cancelDown.Display(dis->hDC);
                        break;
                    }
                } else {
                    // Releasing a button restores its raised image.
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
        }
        return TRUE;

    case WM_COMMAND:
        // A click on an item moves the caret back to the quantity.
        dlgInfo = (TradeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case BTN_OK:
            short item, qty;
            dlgInfo = (TradeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
            if (HandleTrade(hDlg, &item, &qty)) {
                EndDialog(hDlg, TRUE);
            }
            break;
        case BTN_CANCEL:
            *dlgInfo->tradeDone = FALSE;
            EndDialog(hDlg, TRUE);
            break;
        case kQuantity:
            if (HIWORD(lParam) == EN_UPDATE)
                FilterChars(hDlg, kQuantity);
            break;
        default:
            if (wParam >= kFirstItem && wParam <= kLastItem)
                SetFocus(GetDlgItem(hDlg, kQuantity));
            break;
        }

        // Returning TRUE also suppresses default handling for other notifications.
        return TRUE;
    }
    return FALSE;
}

// Show the current stock beside each item the party can request.
// lastTradeItem is the zero-based choice from the previous request.
//
// tradeDone is the caller's result word. The trader's reply dialog uses
// the same word to report whether the player accepted the offer.
void InitTradeDlg(HWND hDlg, int *tradeDone)
{
    int i;
    int dlgXUnit, dlgYUnit;
    signed char text[100];
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    TradeDlgInfo *dlgInfo;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // The first visit maps the dialog a second time before centering it.
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc("Trade Dialog", &newRect)) {
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    } else {
        SetWindowPos(hDlg, 0, newRect.left, newRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    }

    // The labels, choices and stock counts use consecutive control IDs.
    for (i = kTradePrompt; i <= kMoneyStock; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

    // Each row pairs an item name with the amount aboard the wagon.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x385, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kFirstItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetOxen(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kOxenStock), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x387, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kClothingItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetClothing(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kClothingStock), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x389, text, sizeof text);
    AnsiLower(text);
    SetWindowText(GetDlgItem(hDlg, kBulletsItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetBullets(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kBulletsStock), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x38b, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kWheelsItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetWheels(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kWheelsStock), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x38d, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kAxlesItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetAxles(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kAxlesStock), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, 0x38f, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kTonguesItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetTongues(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kTonguesStock), text);

    LoadString(Main::hInstance, 0x391, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kFoodItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetTotalFood(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kFoodStock), text);

    strcpy(text, "money (in dollars)");
    SetWindowText(GetDlgItem(hDlg, kLastItem), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetMoney() / 100, text, 10);
    SetWindowText(GetDlgItem(hDlg, kMoneyStock), text);

    // Restore the previous selection without carrying over its quantity.
    if (lastTradeItem > -1 && lastTradeItem < 8) {
        SendMessage(GetDlgItem(hDlg, lastTradeItem + kFirstItem),
                    BM_SETCHECK, 1, 0);
    }

    PostMessage(GetDlgItem(hDlg, kQuantity), EM_LIMITTEXT, 4, 0);

    // Keep the images for the lifetime of the dialog.
    dlgInfo = new TradeDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "TradeDudeDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);

    // Replace the initial result pointer with the complete dialog state.
    dlgInfo->tradeDone = tradeDone;
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    SetFocus(GetDlgItem(hDlg, kQuantity));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}

// Ask the trader for a counteroffer. Return FALSE to keep the request
// window open when a positive quantity has no matching selection.
//
// A zero quantity closes the request without involving the trader.
// The dialog result and the result of the exchange are separate.
int HandleTrade(HWND hDlg, short *itemSelected, short *qty)
{
    TradeDlgInfo *dlgInfo;
    FARPROC dlgProcInstance;
    signed char text[8];
    int item;

    dlgInfo = (TradeDlgInfo *)GetWindowLong(hDlg, DWL_USER);

    // The edit control limits the request to four digits.
    GetWindowText(GetDlgItem(hDlg, kQuantity), text, 5);
    *qty = atoi(text);

    item = 0;
    while (item < 8 &&
           !SendMessage(GetDlgItem(hDlg, kFirstItem + item), BM_GETCHECK, 0, 0))
        ++item;

    if (item < 8) {
        *itemSelected = item;
        lastTradeItem = item;
    } else
        *itemSelected = -1;

    // A positive quantity needs a selection before we can ask for a trade.
    if (*qty > 0) {
        if (*itemSelected != -1) {
            // SetupTrade supplies both the response text and the choice of buttons.
            *dlgInfo->tradeDone = SetupTrade(*itemSelected, *qty);
            dlgProcInstance = MakeProcInstance((FARPROC)TradeDudeDlgProc,
                                               Main::hInstance);
            DialogBoxParam(Main::hInstance, MAKEINTRESOURCE(253),
                           hDlg, (DLGPROC)dlgProcInstance,
                           (long)dlgInfo->tradeDone);
            FreeProcInstance(dlgProcInstance);
            return TRUE;
        } else {
            OTMessageBox(hDlg, OT_TEXT_TRADE_SELECTION, "Trading Error", MB_OK);
            return FALSE;
        }
    } else {
        return TRUE;
    }
}
