// STORE.CPP. Outfitting the wagon and buying supplies at a landmark.
#define WINVER 0x030a
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "../app/main.h"
#include <windows.h>
#include "../app/gendlg.h"
#include "../app/application_messages.h"
#include "../trail/usergame.h"
#include "../trail/usermsg.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "trade_adjustment_list.h"
#include "store_prices.h"
#include "store.h"

#pragma intrinsic(memset, strlen, strcat)
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

typedef char StoreDialogLayout[
    sizeof(DIBObj) == 0x28 && sizeof(RaisedPanel) == 0x10 &&
    offsetof(StoreDlgInfo, explainUp) == 0 &&
    offsetof(StoreDlgInfo, explainDown) == 0x28 &&
    offsetof(StoreDlgInfo, buyUp) == 0x50 &&
    offsetof(StoreDlgInfo, cancelUp) == 0xa0 &&
    offsetof(StoreDlgInfo, backDIB) == 0xf0 &&
    offsetof(StoreDlgInfo, panel) == 0x118 &&
    sizeof(StoreDlgInfo) == 0x128 ? 1 : -1];

CSupplyList* slist = 0;

static inline StoreDlgInfo* DialogInfo(HWND hDlg)
{
    return (StoreDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
}

#pragma optimize("s", off)
#pragma optimize("t", on)

BOOL CALLBACK StoreDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    static DLGPROC dlgProc;
    StoreDlgInfo* dlgInfo;
    HDC hDC;
    LPDRAWITEMSTRUCT dis;

    switch (iMsg) {
    case WM_DESTROY: {
        RemovePropA(hDlg, "first");

        if (slist != 0) {
            delete slist;
        }

        dlgInfo = DialogInfo(hDlg);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }

        if (IsWindow(Main::hNonModalChild1) != 0) {
            DestroyWindow(Main::hNonModalChild1);
        }
        return TRUE;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        dlgInfo = DialogInfo(hDlg);
        dlgInfo->backDIB.Display(hDC);
        FillRect(hDC, &dlgInfo->panel.rect, Main::hBackBrush);
        EndPaint(hDlg, &ps);

        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return FALSE;
    }

    case WM_ERASEBKGND:
        return TRUE;

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = DialogInfo(hDlg);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case cancelButton:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            case explainButton:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
            case buyButton:
                dlgInfo->buyUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case cancelButton:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                case explainButton:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case buyButton:
                    dlgInfo->buyDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case cancelButton:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                case explainButton:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                case buyButton:
                    dlgInfo->buyUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitStoreDlg(hDlg, (int)lParam);
        SetPropA(hDlg, "first", (HANDLE)lParam);
        slist = new CSupplyList;
        return TRUE;

    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case cancelButton: {
            if (GetPropA(hDlg, "first") != 0) {
                PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            } else {
                PostMessageA(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            }
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            return TRUE;
        }

        case explainButton:
            dlgProc = (DLGPROC)StoreExplainDlgProc;
            CreateDialogParamA(
                Main::hSuppInst,
                MAKEINTRESOURCE(kStoreInformationDialog),
                hDlg,
                dlgProc,
                0);
            SetFocus(Main::hNonModalChild1);
            return TRUE;

        case buyButton:
            // Win95 passes the command source as the first-shop flag.
            if (GetStoreInfo(hDlg, (int)lParam)) {
                Main::newGameData = 1;
                PostMessageA(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
                DestroyWindow(hDlg);
                Main::hNonModalDlg = 0;
            }
            return TRUE;

        case quantity + ox:
        case quantity + clothes:
        case quantity + bullet:
        case quantity + wheel:
        case quantity + axle:
        case quantity + tongue:
        case quantity + food:
            switch (HIWORD(wParam)) {
            case EN_CHANGE:
                UpdateStoreTotals(hDlg);
                break;
            case EN_UPDATE:
                FilterChars(hDlg, wParam);
                break;
            }
            break;
        }
        return FALSE;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        int id = GetWindowLongA((HWND)lParam, GWL_ID);
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));

        if (id >= quantity && id <= quantity + food) {
            return (LONG)Main::hEditBrush;
        }

        if (id == storeTitle || id == columnHeading || id == columnHeading + 1 ||
            id == columnHeading + 2 || id == columnHeading + 3 || id == columnHeading + 4) {
            SelectObject(hDC, Main::hFont);
        } else {
            SelectObject(hDC, Main::hSmallFont);
        }
        return (LONG)Main::hBackBrush;
    }

    case kMenuOpen:
    case kAppInactive:
    case kSoundOff:
        if (IsWindow(Main::hNonModalChild1) != 0) {
            PostMessageA(Main::hNonModalChild1, iMsg, 0, 0);
        }
        return TRUE;

    default:
        return FALSE;
    }
}

#include "store_fields.inl"

// Each failed capacity check reports the maximum and moves focus to
// the corresponding edit control. Continue checking the remaining goods.
#define CAPACITY_ERROR(item, maximum, prefix, title, titleSize)             \
    do {                                                                   \
        memset(text, 0, sizeof text);                                      \
        memset(caption, 0, sizeof caption);                                \
        LoadStringA(Main::hSuppInst, prefix, text, sizeof text - 1);        \
        _itoa(maximum, text + strlen(text), 10);                           \
        strcat(text, " ");                                                 \
        char* nextpart = text + strlen(text);                              \
        LoadStringA(Main::hInstance, 500 + item, nextpart,                  \
                    sizeof text - 1 - strlen(text));                       \
        CharLowerA(nextpart);                                              \
        strcat(text, ".");                                                 \
        LoadStringA(Main::hSuppInst, title, caption, titleSize);            \
        OTMessageBox(hDlg, text, caption, MB_OK);                           \
        SetFocus(GetDlgItem(hDlg, quantity + item));                        \
        retval = FALSE;                                                    \
    } while (0)

int GetStoreInfo(HWND hDlg, int firstShop)
{
    BOOL trans;
    char caption[30];
    char text[150];
    int retval = TRUE;

    if (GetDlgItemInt(hDlg, quantity + ox, &trans, FALSE) +
        CUserGame::usergame->GetOxen() > oxenmax) {
        CAPACITY_ERROR(ox, oxenmax, 0x639, 0x636, sizeof caption - 1);
    } else if (firstShop) {
        if (GetDlgItemInt(hDlg, quantity + ox, &trans, FALSE) +
            CUserGame::usergame->GetOxen() == 0) {
            memset(text, 0, sizeof text);
            memset(caption, 0, sizeof caption);
            LoadStringA(Main::hSuppInst, 0x63b, text, sizeof text - 1);
            LoadStringA(Main::hSuppInst, 0x63c, caption, sizeof caption - 1);
            OTMessageBox(hDlg, text, caption, MB_OK);
            SetFocus(GetDlgItem(hDlg, quantity + ox));
            retval = FALSE;
        }
    }

    if (GetDlgItemInt(hDlg, quantity + clothes, &trans, FALSE) +
        CUserGame::usergame->GetClothing() > clothesmax) {
        CAPACITY_ERROR(clothes, clothesmax, 0x63a, 0x636, sizeof caption - 1);
    }

    if (GetDlgItemInt(hDlg, quantity + bullet, &trans, FALSE) * 20 +
        CUserGame::usergame->GetBullets() > bulletsmax) {
        CAPACITY_ERROR(bullet, bulletsmax / 20, 0x63a, 0x636, sizeof caption - 1);
    }

    if (GetDlgItemInt(hDlg, quantity + wheel, &trans, FALSE) +
        CUserGame::usergame->GetWheels() > wheelmax) {
        CAPACITY_ERROR(wheel, wheelmax, 0x63a, 0x636, sizeof caption - 1);
    }

    if (GetDlgItemInt(hDlg, quantity + axle, &trans, FALSE) +
        CUserGame::usergame->GetAxles() > axlemax) {
        CAPACITY_ERROR(axle, axlemax, 0x63a, 0x636, sizeof caption - 1);
    }

    if (GetDlgItemInt(hDlg, quantity + tongue, &trans, FALSE) +
        CUserGame::usergame->GetTongues() > tonguemax) {
        CAPACITY_ERROR(tongue, tonguemax, 0x63a, 0x636, sizeof caption);
    }

    if (GetDlgItemInt(hDlg, quantity + food, &trans, FALSE) +
        CUserGame::usergame->GetTotalFood() > foodmax) {
        CAPACITY_ERROR(food, foodmax, 0x63a, 0x637, sizeof caption - 1);
    }

    if (retval) {
        long cost;
        char* tempPtr;

        memset(text, 0, sizeof text);
        GetWindowTextA(GetDlgItem(hDlg, storeTotal), text, sizeof text - 1);
        tempPtr = strstr(text, ".");
        cost = atoi(tempPtr + 1);
        cost += GetDlgItemInt(hDlg, storeTotal, &trans, FALSE) * 100;

        if (cost > CUserGame::usergame->GetMoney()) {
            memset(text, 0, sizeof text);
            memset(caption, 0, sizeof caption);
            LoadStringA(Main::hSuppInst, 0x63d, text, sizeof text - 1);
            // Win95 passes the message length even for this 30-byte caption.
            LoadStringA(Main::hSuppInst, 0x638, caption, sizeof text - 1);
            OTMessageBox(hDlg, text, caption, MB_OK);
            SetFocus(GetDlgItem(hDlg, quantity + ox));
            retval = FALSE;
        } else {
            CUserGame::usergame->SetMoney(CUserGame::usergame->GetMoney() - cost);
        }

        if (retval) {
            int str;

            slist->sl[ox] = GetDlgItemInt(hDlg, quantity + ox, &trans, FALSE);
            slist->sl[clothes] = GetDlgItemInt(hDlg, quantity + clothes, &trans, FALSE);
            slist->sl[bullet] =
                GetDlgItemInt(hDlg, quantity + bullet, &trans, FALSE) * 20;
            slist->sl[wheel] = GetDlgItemInt(hDlg, quantity + wheel, &trans, FALSE);
            slist->sl[axle] = GetDlgItemInt(hDlg, quantity + axle, &trans, FALSE);
            slist->sl[tongue] = GetDlgItemInt(hDlg, quantity + tongue, &trans, FALSE);
            slist->sl[food] = GetDlgItemInt(hDlg, quantity + food, &trans, FALSE);

            slist->AddToWagon();
            slist->FillInSupplies("");

            str = GetPropA(hDlg, "first") == 0 ? 0x481 : 0x47e;

            if (slist->sl[ox] != 0 ||
                slist->sl[clothes] != 0 ||
                slist->sl[bullet] != 0 ||
                slist->sl[wheel] != 0 ||
                slist->sl[axle] != 0 ||
                slist->sl[tongue] != 0 ||
                slist->sl[food] != 0) {
                CUserMessage::usermessage.FillInMessage(str);
            }
        }
    }

    return retval;
}

#undef CAPACITY_ERROR

// Set up the first outfitting or a later store visit. Keep the common
// background layout and load the current landmark's store picture into it.
void InitStoreDlg(HWND hDlg, int firstShop)
{
    RECT parentRect;
    POINT pt;
    StoreDlgInfo* dlgInfo;

    GetClientRect(GetParent(hDlg), &parentRect);
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(
        hDlg,
        0,
        pt.x,
        pt.y,
        parentRect.right - parentRect.left - 20,
        parentRect.bottom - parentRect.top - 20,
        SWP_NOZORDER);

    MapStoreControls(hDlg, firstShop);
    FillStoreFields(hDlg, firstShop);
    UpdateStoreTotals(hDlg);

    dlgInfo = new StoreDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WelcomeDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    dlgInfo->explainUp.LoadRes(Main::hInstance, 0x2808);
    dlgInfo->explainDown.LoadRes(Main::hInstance, 0x2809);
    dlgInfo->buyUp.LoadRes(Main::hInstance, 0x282a);
    dlgInfo->buyDown.LoadRes(Main::hInstance, 0x282b);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x5dd);
    dlgInfo->backDIB.LoadDIB(Main::hSuppInst, CLandmark::landmark->GetStoreBmpID(), 0, 0, 0, 0);
    dlgInfo->panel.LoadRes(Main::hSuppInst, MAKEINTRESOURCE(0x5de));

    SetWindowLongA(hDlg, DWL_USER, (long)dlgInfo);
    ResizeControl(hDlg, explainButton, dlgInfo->explainUp.width, dlgInfo->explainUp.height);
    ResizeControl(hDlg, buyButton, dlgInfo->buyUp.width, dlgInfo->buyUp.height);
    ResizeControl(hDlg, cancelButton, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
}

#pragma optimize("", on)
