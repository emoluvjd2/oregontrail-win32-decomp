// Track quantities and prices as the player fills a shopping list.

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <windows.h>
#include <mmsystem.h>

// Store prices depend on the current landmark.
// The wagon keeps quantities in the units used by the party.

#include "usergame.h"
#include "constant.h"
// USERGAME.CPP owns the base prices. Each stop sets a multiplier.
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "usermsg.h"
#include "log.h"

// The store works in cents. GetCost applies the local multiplier
// to one item, discards any fraction of a cent and then multiplies
// by quantity. Rounding the whole purchase would give a different
// price at some stops.
//
// A box holds twenty bullets. The quantity and inventory columns
// show boxes, but the price table and the wagon count bullets.
// Even a partly used box counts as one in the inventory display.
//
// The dialog builds a supply list from the controls when the player
// confirms the purchase. AddToWagon transfers the supplies and the
// message records the items bought on this visit.

// The purchase list is shared by the controls in the store dialog.
// The displayed totals change as the player edits each quantity.

static CSupplyList *slist = 0;

// The store and its instructions each keep their bitmaps in DWL_USER.
struct StoreDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj buyUp, buyDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
    RaisedPanel panel;
};
// StoreDlgInfo occupies 204 bytes in the Win16 build.

// The two audio buttons are available on the CD release only.

struct StoreExDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
};
// StoreExDlgInfo occupies 168 bytes in the Win16 build.

void FillStoreFields(HWND hDlg, int firstShop);
int GetStoreInfo(HWND hDlg, int firstShop);
void InitStoreDlg(HWND hDlg, int firstShop);
void MapStoreControls(HWND hDlg, int firstShop);
void UpdateStoreTotals(HWND hDlg);

// WM_COMMAND can bypass other case labels in this procedure. Keep
// assignments next to the messages that supply their values.
//
// Recalculate the bill as quantities change. The first store visit has
// different exit rules from purchases along the trail.
int far pascal StoreDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam)
{
    // The child dialog needs a callback bound to this instance.
    StoreDlgInfo *dlgInfo;
    static DLGPROC dlgProc;

    switch (iMsg) {

    case WM_INITDIALOG:
        // The first-shop flag stays with the window until WM_DESTROY.
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitStoreDlg(hDlg, (int)lParam);
        SetProp(hDlg, "first", (HANDLE)lParam);
        slist = new CSupplyList;
        return TRUE;

    case WM_DESTROY:
        RemoveProp(hDlg, "first");
        if (slist)
            delete slist;
        dlgInfo = (StoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (IsWindow(Main::hNonModalChild1))
            DestroyWindow(Main::hNonModalChild1);
        return TRUE;

    case WM_ERASEBKGND:
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        }
        else if (GetClassWord(wParam, GCW_HCURSOR)) {
            SetCursor(GetClassWord(wParam, GCW_HCURSOR));
            return TRUE;
        } else {
            return FALSE;
        }

    case WM_CTLCOLOR:

        // Only the quantity fields accept input. The remaining columns
        // use the panel background, even though they are edit controls.
        int id; id = GetWindowWord(LOWORD(lParam), GWW_ID);
        SelectPalette(wParam, Main::hPal, 0);

        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        if (id < STORE_QUANTITY || id > STORE_QUANTITY + food) {
            if (HIWORD(lParam) == CTLCOLOR_BTN ||
                id == STORE_TITLE ||
                id == STORE_HEADING ||
                id == STORE_HEADING + 1 ||
                id == STORE_HEADING + 2 ||
                id == STORE_HEADING + 3 ||
                id == STORE_HEADING + 4)
                SelectObject(wParam, Main::hFont);
            else
                SelectObject(wParam, Main::hSmallFont);

            return Main::hBackBrush;
        } else {
            return Main::hEditBrush;
        }

    case WM_PAINT:
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        HDC hDC; hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        dlgInfo = (StoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC);
        FillRect(hDC, &dlgInfo->panel.rect, Main::hBackBrush);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return FALSE;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis; dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (StoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);

        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_EXPLAIN:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
            case BTN_BUY:
                dlgInfo->buyUp.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_EXPLAIN:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case BTN_BUY:
                    dlgInfo->buyDown.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Mouse release restores the same face as the initial draw.
                switch (wParam) {
                case BTN_EXPLAIN:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                case BTN_BUY:
                    dlgInfo->buyUp.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case STORE_QUANTITY + ox:
        case STORE_QUANTITY + clothes:
        case STORE_QUANTITY + bullet:
        case STORE_QUANTITY + wheel:
        case STORE_QUANTITY + axle:
        case STORE_QUANTITY + tongue:
        case STORE_QUANTITY + food:
            switch (HIWORD(lParam)) {
            case EN_CHANGE:
                UpdateStoreTotals(hDlg);
                break;
            case EN_UPDATE:
                FilterChars(hDlg, wParam);
                break;
            }
            break;

        case BTN_BUY:  // Win16 passes the command source as the first-shop flag.
            if (GetStoreInfo(hDlg, (int)lParam)) {
                Main::newGameData = 1;
                PostMessage(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
                DestroyWindow(hDlg);
                Main::hNonModalDlg = 0;
            }
            return TRUE;

        case BTN_CANCEL:
            int firstShop; firstShop = GetProp(hDlg, "first");
            if (firstShop)
                PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            else
                PostMessage(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            return TRUE;

        case BTN_EXPLAIN:
            dlgProc = MakeProcInstance(
                (FARPROC)StoreExplainDlgProc,
                Main::hInstance);
            CreateDialog(Main::hSuppInst, MAKEINTRESOURCE(DLG_STORE_INFO),
                         hDlg, dlgProc);
            SetFocus(Main::hNonModalChild1);
            return TRUE;
        }
        return FALSE;

    case OTM_PAUSE:
    case OTM_PAUSE_AUDIO:
    case OTM_SOUND_OFF:
        if (IsWindow(Main::hNonModalChild1))
            PostMessage(Main::hNonModalChild1, iMsg, 0, 0);
        return TRUE;
    }
    return FALSE;
}

// The store uses the record that InitData loaded for the current
// landmark. Each item has a base price in cents. The landmark's
// multiplier sets the local price, which the dialog displays in
// dollars and cents.
//
// The inventory column has two meanings. At the start of the trip
// it shows how much the party can carry. Later it shows what the
// party already has. Ammunition is stored by the round, but both
// prices and quantities in the store are for boxes of twenty.
//
// Cash is the last field. Its value comes from the party record.

// STORE.CPP. Prices and inventory for the current landmark.
void FillStoreFields(HWND hDlg, int firstShop)
{
    char text[100];
    int i;
    int argList[2];

    // A named landmark replaces the generic store title.
    if (landmark->GetName() != landmark->GetName(0)) {
        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, landmark->GetName(), text, sizeof text - 1);
        strcat(text, " General Store");
        SetWindowText(GetDlgItem(hDlg, STORE_TITLE), text);
    }

    // The first shop shows capacity instead of current supplies.
    if (firstShop)
    {
        memset(text, 0, sizeof text);
        itoa(oxenmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + ox), text);
        memset(text, 0, 10);
        itoa(clothesmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + clothes), text);
        memset(text, 0, 10);
        itoa(bulletsmax / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + bullet), text);
        memset(text, 0, 10);
        itoa(wheelmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + wheel), text);
        memset(text, 0, 10);
        itoa(axlemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + axle), text);
        memset(text, 0, 10);
        itoa(tonguemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + tongue), text);
        memset(text, 0, 10);
        itoa(foodmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + food), text);
    } else {
        // Later stores display the supplies already on the wagon.
        SetWindowText(GetDlgItem(hDlg, STORE_HEADING), "Have");
        memset(text, 0, sizeof text);
        itoa(usergame->GetOxen(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + ox), text);
        memset(text, 0, sizeof text);
        itoa(usergame->GetClothing(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + clothes), text);
        memset(text, 0, sizeof text);
        // Count a partially filled box as a whole one.
        itoa((usergame->GetBullets() + 19) / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + bullet), text);
        memset(text, 0, sizeof text);
        itoa(usergame->GetWheels(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + wheel), text);
        memset(text, 0, sizeof text);
        itoa(usergame->GetAxles(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + axle), text);
        memset(text, 0, sizeof text);
        itoa(usergame->GetTongues(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + tongue), text);
        memset(text, 0, sizeof text);
        itoa(usergame->GetTotalFood(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + food), text);
    }

    // Display the local price in dollars and cents.
    for (i = 0; i < numsupplies; ++i)
    {
        LoadString(Main::hInstance, 500 + i, text, sizeof text);
        SetWindowText(GetDlgItem(hDlg, STORE_ITEM_NAME + i), text);

        if (i == bullet) {
            // Ammunition is sold by the box of twenty.
            argList[0] = landmark->GetCost(i, 20) / 100;
            argList[1] = landmark->GetCost(i, 20) % 100;
        } else {
            argList[0] = landmark->GetCost(i, 1) / 100;
            argList[1] = landmark->GetCost(i, 1) % 100;
        }
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), text);
    }

    // Savings are stored in cents.
    argList[0] = usergame->GetMoney() / 100;
    argList[1] = usergame->GetMoney() % 100;
    wvsprintf(text, "$%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, STORE_CASH), text);
}

// A first purchase must leave the party with oxen. On later visits
// the party can have supplies on hand before placing an order.
// Check the total stock, including any partial box of ammunition,
// against the wagon limits before changing the party record.
//
// The same message formatter is used for the dialog and journal.
// Check each capacity and the party cash before adding anything to the wagon.
int GetStoreInfo(HWND hDlg, int firstShop)
{
    int retval = TRUE;
    BOOL trans;
    signed char text[150];
    signed char *nextpart;
    signed char caption[30];

    // At the first store the party needs at least one ox to leave.
    if (usergame->GetOxen() +
        GetDlgItemInt(hDlg, STORE_QUANTITY + ox, &trans, FALSE) > oxenmax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x639, text, sizeof text - 1);
        itoa(oxenmax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + ox, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + ox));
        retval = FALSE;
    }

    // Only the first store refuses a purchase that leaves the team empty.
    else if (firstShop && usergame->GetOxen() + GetDlgItemInt(hDlg, STORE_QUANTITY + ox, &trans, FALSE) == 0) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63b, text, sizeof text - 1);
        LoadString(Main::hSuppInst, 0x63c, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + ox));
        retval = FALSE;
    }

    // Clothing is counted in sets, including those already on the wagon.
    if (usergame->GetClothing() +
        GetDlgItemInt(hDlg, STORE_QUANTITY + clothes, &trans, FALSE) > clothesmax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(clothesmax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + clothes, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + clothes));
        retval = FALSE;
    }

    // Compare rounds against the limit and quote the maximum in boxes.
    if (usergame->GetBullets() +
        GetDlgItemInt(hDlg, STORE_QUANTITY + bullet, &trans, FALSE) * 20 > bulletsmax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(bulletsmax / 20, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + bullet, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + bullet));
        retval = FALSE;
    }

    // Each kind of spare wagon part has a separate limit.
    if (usergame->GetWheels() + GetDlgItemInt(hDlg, STORE_QUANTITY + wheel, &trans, FALSE) > wheelmax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(wheelmax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + wheel, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + wheel));
        retval = FALSE;
    }

    // Check spare axles independently of the wheel count.
    if (usergame->GetAxles() + GetDlgItemInt(hDlg, STORE_QUANTITY + axle, &trans, FALSE) > axlemax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(axlemax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + axle, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + axle));
        retval = FALSE;
    }

    // The tongue warning alone uses the full caption buffer length.
    if (usergame->GetTongues() + GetDlgItemInt(hDlg, STORE_QUANTITY + tongue, &trans, FALSE) > tonguemax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(tonguemax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + tongue, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x636, caption, sizeof caption);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + tongue));
        retval = FALSE;
    }

    // Both fresh and stored food count toward capacity.
    if (usergame->GetTotalFood() + GetDlgItemInt(hDlg, STORE_QUANTITY + food, &trans, FALSE) > foodmax) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63a, text, sizeof text - 1);
        itoa(foodmax, (LPSTR)text + strlen(text), 10);
        strcat(text, " ");
        nextpart = text + strlen(text);
        LoadString(Main::hInstance, 500 + food, nextpart,
                    sizeof text - strlen(text) - 1);
        AnsiLower(nextpart);
        strcat(text, ".");
        LoadString(Main::hSuppInst, 0x637, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + food));
        retval = FALSE;
    }

    // The total control contains dollars and two decimal places.
    if (retval) {
        memset(text, 0, sizeof text);
        GetWindowText(GetDlgItem(hDlg, STORE_TOTAL), text, sizeof text - 1);
        LPSTR tempPtr = strstr((char *)text, ".");
        tempPtr = tempPtr + 1;
        long cost = atoi((const signed char *)tempPtr);
        cost += (long)GetDlgItemInt(hDlg, STORE_TOTAL, &trans, FALSE) * 100;
        if (cost > usergame->GetMoney()) {
            memset(text, 0, sizeof text);
            memset(caption, 0, sizeof caption);
            LoadString(Main::hSuppInst, 0x63d, text, sizeof text - 1);
            LoadString(Main::hSuppInst, 0x638, caption, sizeof text - 1);  // The CD uses the message length here.
            OTMessageBox(hDlg, text, caption, MB_OK);
            SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + ox));
            retval = FALSE;
        } else {
            usergame->SetMoney(usergame->GetMoney() - cost);
        }
    }

    // Add goods only after all seven quantities and the cash check pass.
    if (retval) {
        slist->sl[ox] = GetDlgItemInt(hDlg, STORE_QUANTITY + ox, &trans, FALSE);
        slist->sl[clothes] = GetDlgItemInt(hDlg, STORE_QUANTITY + clothes, &trans, FALSE);
        slist->sl[bullet] = GetDlgItemInt(hDlg, STORE_QUANTITY + bullet, &trans, FALSE) * 20;
        slist->sl[wheel] = GetDlgItemInt(hDlg, STORE_QUANTITY + wheel, &trans, FALSE);
        slist->sl[axle] = GetDlgItemInt(hDlg, STORE_QUANTITY + axle, &trans, FALSE);
        slist->sl[tongue] = GetDlgItemInt(hDlg, STORE_QUANTITY + tongue, &trans, FALSE);
        slist->sl[food] = GetDlgItemInt(hDlg, STORE_QUANTITY + food, &trans, FALSE);
        slist->AddToWagon();
        slist->FillInSupplies("");
        unsigned int str;
        if (GetProp(hDlg, "first"))
            str = 0x47e;
        else
            str = 0x481;
        if (slist->sl[ox] != 0 ||
            slist->sl[clothes] != 0 ||
            slist->sl[bullet] != 0 ||
            slist->sl[wheel] != 0 ||
            slist->sl[axle] != 0 ||
            slist->sl[tongue] != 0 ||
            slist->sl[food] != 0) {
            usermessage.FillInMessage(str);
        }
    }

    // A failed check keeps the dialog open with the offending field selected.
    return retval;
}

// Only the opening store offers instructions and shows wagon capacity.

// Fill the controls and calculate the initial bill before loading the
// artwork. The first visit shows the opening inventory. Later visits
// use the quantities that survived the journey to the current stop.

// The background image depends on the current landmark.
void InitStoreDlg(HWND hDlg, int firstShop)
{
    RECT parentRect;
    POINT pt;
    StoreDlgInfo *dlgInfo;

    // Leave the frame visible around the shop. All four coordinates
    // are relative to the parent window's client area.

    GetClientRect(GetParent(hDlg), &parentRect);
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);

    MapStoreControls(hDlg, firstShop);
    FillStoreFields(hDlg, firstShop);
    UpdateStoreTotals(hDlg);

    dlgInfo = new StoreDlgInfo;
    if (!dlgInfo) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "WelcomeDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    // The button faces come from the application, the scenery from the DLL.
    dlgInfo->explainUp.LoadRes(Main::hInstance, 0x2808);
    dlgInfo->explainDown.LoadRes(Main::hInstance, 0x2809);
    dlgInfo->buyUp.LoadRes(Main::hInstance, 0x282a);
    dlgInfo->buyDown.LoadRes(Main::hInstance, 0x282b);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);

    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x5dd);
    dlgInfo->backDIB.LoadDIB(Main::hSuppInst, landmark->GetStoreBmpID(), 0, 0, 0, 0);
    dlgInfo->panel.LoadRes(Main::hSuppInst, 0x5de);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
}


// Size the columns using the parent dialog font.
// STORE.CPP. Field layout and purchase totals.
// The quantity column stays editable. Other columns are read-only.

void MapStoreControls(HWND hDlg, int firstShop)
{
    int i;
    int dlgXUnit, dlgYUnit;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    MapDlgControl(hDlg, STORE_TITLE, dlgXUnit, dlgYUnit);

    MapDlgControl(hDlg, STORE_HEADING, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 1, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 2, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 3, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 4, dlgXUnit, dlgYUnit);
    for (i = 0; i < numsupplies; ++i) {
        MapDlgControl(hDlg, STORE_INVENTORY + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_INVENTORY + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_INVENTORY + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);

        MapDlgControl(hDlg, STORE_ITEM_NAME + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_ITEM_NAME + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_ITEM_NAME + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY);

        MapDlgControl(hDlg, STORE_UNIT_PRICE + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);

        MapDlgControl(hDlg, STORE_ITEM_TOTAL + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);
    }

    // The field length follows the full capacity of the wagon.
    char text[10];
    // GetStoreInfo checks how much room is actually left.
    MapDlgControl(hDlg, STORE_QUANTITY + ox, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + ox), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(oxenmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + ox), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + clothes, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + clothes), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(clothesmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + clothes), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + bullet, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + bullet), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(bulletsmax / 20, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + bullet), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + wheel, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + wheel), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(wheelmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + wheel), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + axle, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + axle), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(axlemax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + axle), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + tongue, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + tongue), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(tonguemax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + tongue), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + food, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + food), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(foodmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + food), EM_LIMITTEXT, strlen(text), 0L);

    // Only the first store offers the explanation dialog.
    MapDlgControl(hDlg, STORE_TOTAL_LABEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_TOTAL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_CASH_LABEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_CASH, dlgXUnit, dlgYUnit);
    if (firstShop)
        MapDlgControl(hDlg, BTN_EXPLAIN, dlgXUnit, dlgYUnit);
    else
        ShowWindow(GetDlgItem(hDlg, BTN_EXPLAIN), SW_HIDE);
    MapDlgControl(hDlg, BTN_BUY, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
}

// Add up the bill in cents. The item and store totals both use
// the two words in argList to display dollars and cents.

void UpdateStoreTotals(HWND hDlg)
{
    BOOL trans;
    int i;
    long subTotals[numsupplies];
    long total;
    int argList[2];
    char text[9];

    total = 0;
    for (i = 0; i < numsupplies; ++i) {
        if (i == bullet)
            // GetCost expects individual units, but the dialog counts boxes.
            subTotals[i] =
                landmark->GetCost(i, GetDlgItemInt(hDlg, STORE_QUANTITY + i, &trans, FALSE) * 20);
        else
            subTotals[i] =
                landmark->GetCost(i, GetDlgItemInt(hDlg, STORE_QUANTITY + i, &trans, FALSE));

        memset(text, 0, sizeof text);
        argList[0] = subTotals[i] / 100;
        argList[1] = subTotals[i] % 100;
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), text);
        total += subTotals[i];
    }
    argList[0] = total / 100;
    argList[1] = total % 100;
    wvsprintf(text, "%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, STORE_TOTAL), text);
}

// The instructions run in a second modeless dialog. The store keeps
// its own selection and bill while this window has the focus.
//
// The Play button opens Matt's recording. Pausing the application or
// turning off sound stops playback, but closing the window also releases
// the device. The disk version needs only the OK button.

int far pascal StoreExplainDlgProc(HWND hDlg, unsigned short iMsg,
                                   unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;

    RECT dlgRect, parentRect;
    POINT centerPt;
    StoreExDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalChild1 = hDlg;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        MapDlgControl(hDlg, STORE_TEXT1, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, STORE_TEXT2, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, STORE_TEXT3, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, STORE_TEXT4, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // Keep the button images with the modeless window until WM_DESTROY.
        dlgInfo = new StoreExDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "StoreExDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        if (Main::cdROMversion) {
            dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
            dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
            dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
            dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (StoreExDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (Main::cdROMversion && Main::soundOn)
            CloseMCI();
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        }
        else if (GetClassWord(wParam, GCW_HCURSOR)) {
            SetCursor(GetClassWord(wParam, GCW_HCURSOR));
            return TRUE;
        } else {
            return FALSE;
        }

    case WM_ERASEBKGND:
        // Rebuild the palette mapping before filling the whole background.
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));

        SelectPalette(wParam, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(wParam);
        GetClientRect(hDlg, &dlgRect);
        FillRect(wParam, &dlgRect, Main::hBackBrush);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        // Let each instruction label show the same background as its parent.
        SelectPalette(wParam, Main::hPal, 0);

        RealizePalette(wParam);
        SelectObject(wParam, Main::hSmallFont);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis; dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (StoreExDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);

        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == BTN_OK)
                dlgInfo->okUp.Display(dis->hDC);
            else if (wParam == kPlay)
                dlgInfo->playUp.Display(dis->hDC);
            else if (wParam == kStop)
                dlgInfo->stopUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == BTN_OK)
                    dlgInfo->okDown.Display(dis->hDC);
                if (wParam == kPlay)
                    dlgInfo->playDown.Display(dis->hDC);
                if (wParam == kStop)
                    dlgInfo->stopDown.Display(dis->hDC);
            } else {
                // A release restores the raised image for the same button.
                if (wParam == BTN_OK)
                    dlgInfo->okUp.Display(dis->hDC);
                if (wParam == kPlay)
                    dlgInfo->playUp.Display(dis->hDC);
                if (wParam == kStop)
                    dlgInfo->stopUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            DestroyWindow(hDlg);
            Main::hNonModalChild1 = 0;
            break;
        case kPlay:
            if (Main::soundOn) {
                OpenMCI(hDlg, "matthelp.wav");
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::soundOn)
                StopMCI();
            break;
        }
        return TRUE;

    case OTM_SOUND_OFF:
        if (Main::cdROMversion)
            StopMCI();
        return TRUE;

    case OTM_PAUSE:
    case OTM_PAUSE_AUDIO:
        if (Main::cdROMversion && Main::soundOn)
            StopMCI();
        return TRUE;
    }
    return FALSE;
}
