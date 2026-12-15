#include "gamevars.h"
#include "trade/store_prices.h"
#include "landmark.h"
#include "otctrl.h"
#include "usermsg.h"
#include <stdlib.h>
#include <string.h>
static CSupplyList *slist = 0;

// The store and its instructions each keep their bitmaps in DWL_USER.
struct StoreDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj buyUp, buyDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
    RaisedPanel panel;
};
typedef char StoreDialogSize[sizeof(StoreDlgInfo) == 204 ? 1 : -1];

// The two audio buttons are available on the CD release only.

struct StoreExDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
};
typedef char StoreExDialogSize[sizeof(StoreExDlgInfo) == 168 ? 1 : -1];

void FillStoreFields(HWND hDlg, int firstShop);
int GetStoreInfo(HWND hDlg, int firstShop);
void InitStoreDlg(HWND hDlg, int firstShop);
void MapStoreControls(HWND hDlg, int firstShop);
void UpdateStoreTotals(HWND hDlg);
#if __BORLANDC__ >= 0x500
int atoi(const signed char *s);
#endif

// Some switch labels jump past local declarations. BC5 requires the
// assignments to be separate in these cases, even when both statements
// belong to the same source line in the 3.1 debugger.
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

#include "trail/route.h"
#include "trade/store_fields.inl"

#include "trail/messages.h"
// Check each capacity and the party cash before adding anything to the wagon.
int GetStoreInfo(HWND hDlg, int firstShop)
{
    int retval = TRUE;
    BOOL trans;
    signed char text[150];
    signed char *nextpart;
    signed char caption[30];

    // At the first store the party needs at least one ox to leave.
    if (Game::usergame->GetOxen() +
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
    else if (firstShop && Game::usergame->GetOxen() + GetDlgItemInt(hDlg, STORE_QUANTITY + ox, &trans, FALSE) == 0) {
        memset(text, 0, sizeof text);
        memset(caption, 0, sizeof caption);
        LoadString(Main::hSuppInst, 0x63b, text, sizeof text - 1);
        LoadString(Main::hSuppInst, 0x63c, caption, sizeof caption - 1);
        OTMessageBox(hDlg, text, caption, MB_OK);
        SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + ox));
        retval = FALSE;
    }

    // Clothing is counted in sets, including those already on the wagon.
    if (Game::usergame->GetClothing() +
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
    if (Game::usergame->GetBullets() +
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
    if (Game::usergame->GetWheels() + GetDlgItemInt(hDlg, STORE_QUANTITY + wheel, &trans, FALSE) > wheelmax) {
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
    if (Game::usergame->GetAxles() + GetDlgItemInt(hDlg, STORE_QUANTITY + axle, &trans, FALSE) > axlemax) {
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
    if (Game::usergame->GetTongues() + GetDlgItemInt(hDlg, STORE_QUANTITY + tongue, &trans, FALSE) > tonguemax) {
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
    if (Game::usergame->GetTotalFood() + GetDlgItemInt(hDlg, STORE_QUANTITY + food, &trans, FALSE) > foodmax) {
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
        if (cost > Game::usergame->GetMoney()) {
            memset(text, 0, sizeof text);
            memset(caption, 0, sizeof caption);
            LoadString(Main::hSuppInst, 0x63d, text, sizeof text - 1);
            LoadString(Main::hSuppInst, 0x638, caption, sizeof text - 1);  // The CD uses the message length here.
            OTMessageBox(hDlg, text, caption, MB_OK);
            SetFocus(GetDlgItem(hDlg, STORE_QUANTITY + ox));
            retval = FALSE;
        } else {
            Game::usergame->SetMoney(Game::usergame->GetMoney() - cost);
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
            Messages::usermessage.FillInMessage(str);
        }
    }

    // A failed check keeps the dialog open with the offending field selected.
    return retval;
}

// Only the opening store offers instructions and shows wagon capacity.

// Build the controls before loading their images. Keep the two constructor
// return paths distinct, as in InitWelcomeDlg. Borland's optimizer would
// otherwise combine the allocation failure with the normal return.

#pragma option -Od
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
    dlgInfo->backDIB.LoadDIB(Main::hSuppInst, Route::landmark->GetStoreBmpID(), 0, 0, 0, 0);
    dlgInfo->panel.LoadRes(Main::hSuppInst, 0x5de);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
}
#pragma option -O-

// Size the columns using the parent dialog font.
#include "trade/store_controls.inl"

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
