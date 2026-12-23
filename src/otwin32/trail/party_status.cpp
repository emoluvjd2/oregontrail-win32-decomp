// TRVDLG.CPP. Party status and wagon inventory.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "../app/main.h"
#include "../app/application_messages.h"
#include "../app/gendlg.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "travel.h"

enum {
    kStatusClose = 300,
    kStatusOccupation = 4300,
    kStatusSuppliesHeading,
    kStatusHealthHeading,
    kStatusOxenLabel = 4303,
    kStatusClothingLabel = 4304,
    kStatusBulletsLabel = 4305,
    kStatusWheelsLabel = 4306,
    kStatusAxlesLabel = 4307,
    kStatusTonguesLabel = 4308,
    kStatusPreservedFoodLabel = 4309,
    kStatusPerishableFoodLabel = 4310,
    kStatusMoneyLabel = 4311,
    kStatusOxen = 4312,
    kStatusClothing = 4313,
    kStatusBullets = 4314,
    kStatusWheels = 4315,
    kStatusAxles = 4316,
    kStatusTongues = 4317,
    kStatusPreservedFood = 4318,
    kStatusPerishableFood = 4319,
    kStatusMoney = 4320,
    kStatusFirstName = 4321,
    kStatusFirstCondition = 4326,
    kStatusRations = 4332,
    kStatusPace = 4334,
    kStatusWagonWeight = 4335
};

// Localized resource strings.
enum {
    kPoundsSuffix = 955,
    kOxenLabel = 500,
    kClothingLabel = 501,
    kWheelLabel = 503,
    kAxleLabel = 504,
    kTongueLabel = 505
};

struct PartyStatusDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};


static char kStatusPlacement[] = "Status Dialog";

void InitPartyStatusDlg(HWND hDlg);
void UpdatePartyStatusDlg(HWND hDlg);

// TRVDLG.CPP (Win16 21:064b).
// Refresh the modeless window on OTM_REFRESH_STATUS so it can stay open during travel.
BOOL CALLBACK PartyStatusDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    DRAWITEMSTRUCT* dis;
    PAINTSTRUCT ps;
    RECT dlgRect;
    HDC hDC;

    switch (iMsg) {
    case WM_DESTROY:
        delete (PartyStatusDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        // Reuse the position the next time the player inspects the wagon.
        // Clear the child handle so the message loop stops routing keys here.
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc(kStatusPlacement, &dlgRect);
        Main::hNonModalChild2 = 0;
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    case WM_ERASEBKGND: {
        RECT rect;
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, Main::hBackBrush);
        return TRUE;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;
        PartyStatusDlgInfo* dlgInfo = (PartyStatusDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kStatusClose)
                dlgInfo->okUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == kStatusClose)
                    dlgInfo->okDown.Display(dis->hDC);
            } else if (wParam == kStatusClose) {
                dlgInfo->okUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        // Register the modeless window before filling it. Later changes
        // to the party can then update the same set of controls.
        Main::hNonModalChild2 = hDlg;
        InitPartyStatusDlg(hDlg);
        UpdatePartyStatusDlg(hDlg);
        return FALSE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kStatusClose:
            DestroyWindow(hDlg);
            break;
        }
        return TRUE;

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        SelectObject(hDC, Main::hFont);
        int id = GetWindowLongA((HWND)lParam, GWL_ID);
        // Reserve the larger font for the three opening fields and the
        // wagon weight. Inventory and party rows share the smaller font.
        if (id == kStatusOccupation || id == kStatusSuppliesHeading ||
            id == kStatusHealthHeading || id == kStatusWagonWeight)
            SelectObject(hDC, Main::hFont);
        else
            SelectObject(hDC, Main::hSmallFont);
        return (BOOL)Main::hBackBrush;
    }

    case OTM_REFRESH_STATUS:
        // Refresh the values in place so the window stays where the player
        // left it as the journey continues.
        UpdatePartyStatusDlg(hDlg);
        return TRUE;
    }
    return FALSE;
}

void InitPartyStatusDlg(HWND hDlg)
{
    RECT newRect;
    RECT parentRect;
    POINT centerPt;
    RECT dlgRect;
    int dlgXUnit = LOWORD(GetDialogBaseUnits());
    int dlgYUnit = HIWORD(GetDialogBaseUnits());
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc(kStatusPlacement, &newRect)) {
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

    for (int i = kStatusOccupation; i <= kStatusWagonWeight; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kStatusClose, dlgXUnit, dlgYUnit);

    PartyStatusDlgInfo* dlgInfo = new PartyStatusDlgInfo;
    if (!dlgInfo) {
        // The original reuses the Who Am I error caption here.
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, kStatusClose, dlgInfo->okUp.width, dlgInfo->okUp.height);
    SetFocus(GetDlgItem(hDlg, kStatusClose));
    SendMessageA(hDlg, DM_SETDEFID, kStatusClose, 0);
}

static inline void AppendPounds(char* text)
{
    LoadStringA(Main::hInstance, kPoundsSuffix, text + strlen(text), 100 - strlen(text));
}

void UpdatePartyStatusDlg(HWND hDlg)
{
    char text[100];
    int argList[2];
    int i;

    strcpy(text, "Occupation: ");
    LoadStringA(Main::hInstance, CUserGame::usergame->Occupation + 160,
                text + strlen(text), sizeof(text) - strlen(text));
    SetWindowTextA(GetDlgItem(hDlg, kStatusOccupation), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, kOxenLabel, text, sizeof(text));
    strcat(text, ":");
    SetWindowTextA(GetDlgItem(hDlg, kStatusOxenLabel), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Oxen, text, 10);
    SetWindowTextA(GetDlgItem(hDlg, kStatusOxen), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, kClothingLabel, text, sizeof(text));
    strcat(text, ":");
    SetWindowTextA(GetDlgItem(hDlg, kStatusClothingLabel), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Clothing, text, 10);
    strcat(text, " (");
    itoa(CUserGame::usergame->Clothing * 3, text + strlen(text), 10);
    AppendPounds(text);
    strcat(text, ")");
    SetWindowTextA(GetDlgItem(hDlg, kStatusClothing), text);

    SetWindowTextA(GetDlgItem(hDlg, kStatusBulletsLabel), "Bullets:");
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetBullets(), text, 10);
    strcat(text, " (");
    // The line item rounds up partial boxes. The total counts only complete boxes.
    itoa(((CUserGame::usergame->GetBullets() + 19) / 20) * 2, text + strlen(text), 10);
    AppendPounds(text);
    strcat(text, ")");
    SetWindowTextA(GetDlgItem(hDlg, kStatusBullets), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, kWheelLabel, text, sizeof(text));
    strcat(text, ":");
    SetWindowTextA(GetDlgItem(hDlg, kStatusWheelsLabel), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Wheels, text, 10);
    strcat(text, " (");
    itoa(CUserGame::usergame->Wheels * 40, text + strlen(text), 10);
    AppendPounds(text);
    strcat(text, ")");
    SetWindowTextA(GetDlgItem(hDlg, kStatusWheels), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, kAxleLabel, text, sizeof(text));
    strcat(text, ":");
    SetWindowTextA(GetDlgItem(hDlg, kStatusAxlesLabel), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Axles, text, 10);
    strcat(text, " (");
    itoa(CUserGame::usergame->Axles * 70, text + strlen(text), 10);
    AppendPounds(text);
    strcat(text, ")");
    SetWindowTextA(GetDlgItem(hDlg, kStatusAxles), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, kTongueLabel, text, sizeof(text));
    strcat(text, ":");
    SetWindowTextA(GetDlgItem(hDlg, kStatusTonguesLabel), text);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Tongues, text, 10);
    strcat(text, " (");
    itoa(CUserGame::usergame->Tongues * 50, text + strlen(text), 10);
    AppendPounds(text);
    strcat(text, ")");
    SetWindowTextA(GetDlgItem(hDlg, kStatusTongues), text);

    SetWindowTextA(GetDlgItem(hDlg, kStatusPreservedFoodLabel), OT_TEXT_STABLE_FOOD);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->Food, text, 10);
    AppendPounds(text);
    SetWindowTextA(GetDlgItem(hDlg, kStatusPreservedFood), text);

    SetWindowTextA(GetDlgItem(hDlg, kStatusPerishableFoodLabel), OT_TEXT_FRESH_FOOD);
    memset(text, 0, sizeof(text));
    itoa(CUserGame::usergame->GetPerishableFood(), text, 10);
    AppendPounds(text);
    SetWindowTextA(GetDlgItem(hDlg, kStatusPerishableFood), text);

    SetWindowTextA(GetDlgItem(hDlg, kStatusMoneyLabel), "Money:");
    memset(text, 0, sizeof(text));
    strcpy(text, "$");
    argList[0] = CUserGame::usergame->Money / 100;
    argList[1] = CUserGame::usergame->Money % 100;
    wvsprintfA(text + 1, "%4d.%02d", (va_list)argList);
    SetWindowTextA(GetDlgItem(hDlg, kStatusMoney), text);

    memset(text, 0, sizeof(text));
    strcpy(text, OT_TEXT_WAGON_WEIGHT);
    itoa(CUserGame::usergame->GetWagonWeight(), text + strlen(text), 10);
    AppendPounds(text);
    SetWindowTextA(GetDlgItem(hDlg, kStatusWagonWeight), text);

    for (i = 0; i < 5; ++i) {
        short index = static_cast<short>(i);
        if (strlen(CUserGame::usergame->GetName(index))) {
            memset(text, 0, sizeof(text));
            strcpy(text, CUserGame::usergame->GetName(index));
            strcat(text, ": ");
            SetWindowTextA(GetDlgItem(hDlg, i + kStatusFirstName), text);
            memset(text, 0, sizeof(text));
            short condition = CUserGame::usergame->healthcondition[index];
            unsigned int status_id = condition ? condition + 192 :
                static_cast<short>(CUserGame::usergame->GetGroupHealth() / 35) + 176;
            LoadStringA(Main::hInstance, status_id, text, sizeof(text));
            SetWindowTextA(GetDlgItem(hDlg, i + kStatusFirstCondition), text);
        } else {
            SetWindowTextA(GetDlgItem(hDlg, i + kStatusFirstName), "");
            SetWindowTextA(GetDlgItem(hDlg, i + kStatusFirstCondition),
                "");
        }
    }
    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, CUserGame::usergame->GetRations() + IDS_RATIONS, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, kStatusRations), text);
    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, CUserGame::usergame->GetPace() + IDS_PACE, text, sizeof(text));
    SetWindowTextA(GetDlgItem(hDlg, kStatusPace), text);
}
