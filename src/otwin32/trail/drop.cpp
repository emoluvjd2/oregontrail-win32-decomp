// TRVDLG.CPP. Drop supplies from the wagon.
#include <stdlib.h>
#include <string.h>
#include "../app/main.h"
#include <windows.h>
#include "../app/gendlg.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "trvdlg.h"

void InitDropDlg(HWND hDlg, DropInfo* dropInfo);
int GetDropChoice(HWND hDlg, DropInfo* dropInfo);

const int kDropTextSize = 100, kFirstSupplyName = 500;

struct DropDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj cancelUp;
    DIBObj cancelDown;
    int* daysToRest;  // Present in the Win16 record, unused by this dialog.
    DropInfo* dropInfo;
};

// TRVDLG.CPP (Win16 21:1bfb).
// OK and Cancel both return TRUE. An item of -1 tells the caller to discard the choice.
BOOL CALLBACK DropDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    DRAWITEMSTRUCT* dis;
    PAINTSTRUCT ps;
    RECT dlgRect;

    switch (iMsg) {
    case WM_DESTROY:
        delete (DropDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Drop Dialog", &dlgRect);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        HDC hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }

    case WM_ERASEBKGND: {
        RECT rect;
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        // The item controls and buttons paint themselves. Erase only the
        // damaged part of the dialog behind them.
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, Main::hBackBrush);
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;
        DropDlgInfo* dlgInfo = (DropDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kDropOk)
                dlgInfo->okUp.Display(dis->hDC);
            else if (wParam == kDropCancel)
                dlgInfo->cancelUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == kDropOk)
                    dlgInfo->okDown.Display(dis->hDC);
                else if (wParam == kDropCancel)
                    dlgInfo->cancelDown.Display(dis->hDC);
            } else {
                if (wParam == kDropOk)
                    dlgInfo->okUp.Display(dis->hDC);
                else if (wParam == kDropCancel)
                    dlgInfo->cancelUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        InitDropDlg(hDlg, (DropInfo*)lParam);
        return FALSE;

    case WM_COMMAND: {
        DropDlgInfo* dlgInfo = (DropDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kDropOk:
            // GetDropChoice deducts supplies as it validates the request.
            // An excessive quantity leaves the dialog open for correction.
            if (GetDropChoice(hDlg, dlgInfo->dropInfo))
                EndDialog(hDlg, TRUE);
            break;
        case kDropCancel:
            // The caller checks the item number to distinguish Cancel from OK.
            dlgInfo->dropInfo->item = kNoDrop;
            EndDialog(hDlg, TRUE);
            break;
        case kDropQuantity:
            if (HIWORD(wParam) == EN_UPDATE)
                FilterChars(hDlg, kDropQuantity);
            break;
        default:
            // The six item buttons precede the count fields. Selecting one
            // moves the insertion point to the shared quantity box.
            if (LOWORD(wParam) >= kClothingItem && LOWORD(wParam) <= kClothingCount - 1)
                SetFocus(GetDlgItem(hDlg, kDropQuantity));
            break;
        }
        return TRUE;
    }

    case WM_CTLCOLOREDIT:
        return (BOOL)Main::hEditBrush;

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        return (BOOL)Main::hBackBrush;
    }
    }
    return FALSE;
}

void InitDropDlg(HWND hDlg, DropInfo* dropInfo)
{
    RECT newRect;
    RECT parentRect;
    char text[kDropTextSize];
    POINT centerPt;
    RECT dlgRect;
    int dlgXUnit = LOWORD(GetDialogBaseUnits());
    int dlgYUnit = HIWORD(GetDialogBaseUnits());
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc("Drop Dialog", &newRect)) {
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

    for (int i = kDropPrompt; i <= kFoodCount; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kDropCancel, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kDropOk, dlgXUnit, dlgYUnit);

    // Show the weight of one unit beside each name. Food is sold by the
    // pound, and even a partial box of ammunition counts as a full box.
    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, kFirstSupplyName + 1, text, sizeof(text));
    strcat(text, " (");
    itoa(3, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kClothingItem), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetClothing(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kClothingCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, kFirstSupplyName + 2, text, sizeof(text));
    strcat(text, " (");
    itoa(2, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kBulletsItem), text);
    memset(text, 0, sizeof(text));
    itoa((CUserGame::usergame->GetBullets() + kRoundsPerBox - 1) / kRoundsPerBox,
         text, 10);
    SetWindowText(GetDlgItem(hDlg, kBoxCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, kFirstSupplyName + 3, text, sizeof(text));
    strcat(text, " (");
    itoa(40, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kWheelsItem), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetWheels(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kWheelCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, kFirstSupplyName + 4, text, sizeof(text));
    strcat(text, " (");
    itoa(70, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kAxlesItem), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetAxles(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kAxleCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, kFirstSupplyName + 5, text, sizeof(text));
    strcat(text, " (");
    itoa(50, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kTonguesItem), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetTongues(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kTongueCount), text);

    strcpy(text, "Food");
    SetWindowText(GetDlgItem(hDlg, kFoodItem), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetTotalFood(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kFoodCount), text);

    PostMessage(GetDlgItem(hDlg, kDropQuantity), EM_LIMITTEXT, kDropDigits, 0);

    DropDlgInfo* dlgInfo = new DropDlgInfo;
    if (!dlgInfo) {
        // The original reuses this caption from Who Am I.
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->dropInfo = dropInfo;
    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, kDropOk, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, kDropCancel, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, kDropQuantity));
    SendMessageA(hDlg, DM_SETDEFID, kDropOk, 0);
}

// Lowercase just the supply name from the string table so it fits into the sentence.
void DropErrorMessage(unsigned int supplytype, HWND hDlg)
{
    char text[kDropTextSize];
    char* secondhalf;

    strcpy(text, OT_TEXT_DROP_LIMIT);
    secondhalf = text + strlen(text);
    LoadStringA(Main::hInstance, kFirstSupplyName + supplytype, secondhalf, sizeof text - strlen(text));
    CharLowerA(secondhalf);
    strcat(text, ".");
    OTMessageBox(hDlg, text, OT_TEXT_DROP_LIMIT_TITLE, MB_OK);
}
