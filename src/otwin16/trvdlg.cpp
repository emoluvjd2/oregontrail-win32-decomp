// Handle choices and notifications on the trail.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"

// These dialogs can change the route, the supplies on the wagon
// or the amount of time the party spends at a stop.

#include "usergame.h"
#include "landmark.h"
#include "rndevent.h"
#include "oregon.h"
#include "otctrl.h"
#include "log.h"
#include "trvbox.h"
#include "animate.h"
#include "hunting.h"
#include "rivmodel.h"
#include "river.h"
#include "graves.h"
#include "travel.h"
// TRVDLG.CPP. Dialogs opened during travel.
// The route choice changes both the destination and the distance.

// At the last fork the player chooses between paying the Barlow Road
// toll and steering a raft down the Columbia River.

#include "midi.h"


// The event dialog owns the locked sound resource until it closes.
HGLOBAL hSoundRes;
LPSTR sndRes;
#define BARLOW_TOLL_CENTS 500
enum {
    kPrimaryRoute = 0x1132, kAlternateRoute = 0x1135,
    kFirstControl = 0x1130, kLastControl = 0x1136
};
#define ROUTE_BUTTONS       10267
#define FINAL_ROUTE_BUTTONS 10271
// The caller passes a fork number in *which and receives a zero-based route choice.
int far pascal ChooseRouteDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect;
    POINT centerPt;
    struct RouteDlgInfo {
        short *which;
        DIBObj route1UpDIB, route1DownDIB;
        DIBObj route2UpDIB, route2DownDIB;
    };

    RouteDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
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

        dlgInfo = new RouteDlgInfo;
        if (dlgInfo == 0) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", 0);
            PostQuitMessage(0);
        }

        for (i = kFirstControl; i <= kLastControl; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        // The first two forks share artwork. Each choice has a raised and a pressed image.
        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->which = (short *)lParam;
        if (*dlgInfo->which < 3) {
            dlgInfo->route1UpDIB.LoadRes(Main::hInstance, ROUTE_BUTTONS);
            dlgInfo->route1DownDIB.LoadRes(Main::hInstance, ROUTE_BUTTONS + 1);
            dlgInfo->route2UpDIB.LoadRes(Main::hInstance, ROUTE_BUTTONS + 2);
            dlgInfo->route2DownDIB.LoadRes(Main::hInstance, ROUTE_BUTTONS + 3);
        } else {
            dlgInfo->route1UpDIB.LoadRes(Main::hInstance, FINAL_ROUTE_BUTTONS);
            dlgInfo->route1DownDIB.LoadRes(Main::hInstance, FINAL_ROUTE_BUTTONS + 1);
            dlgInfo->route2UpDIB.LoadRes(Main::hInstance, FINAL_ROUTE_BUTTONS + 2);
            dlgInfo->route2DownDIB.LoadRes(Main::hInstance, FINAL_ROUTE_BUTTONS + 3);
        }
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (RouteDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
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
        SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RouteDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kPrimaryRoute)
                dlgInfo->route1UpDIB.Display(dis->hDC);
            else
                dlgInfo->route2UpDIB.Display(dis->hDC);

            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                // Both choices have a pressed image for the current fork.
                if (wParam == kPrimaryRoute)
                    dlgInfo->route1DownDIB.Display(dis->hDC);
                else
                    dlgInfo->route2DownDIB.Display(dis->hDC);

            } else {
                // The route changes only when the command arrives.
                if (wParam == kPrimaryRoute)
                    dlgInfo->route1UpDIB.Display(dis->hDC);
                else
                    dlgInfo->route2UpDIB.Display(dis->hDC);
            }

            break;
        }
        return TRUE;
    // An unpaid toll leaves the dialog open so the player can take the river instead.
    case WM_COMMAND:
        dlgInfo = (RouteDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kPrimaryRoute:
            *dlgInfo->which = 0;
            if (landmark->GetNextLandmark(0) == barlow_toll_road) {
                if (usergame->GetMoney() < BARLOW_TOLL_CENTS) {
                    MessageBox(hDlg,
                               OT_TEXT_TOLL_COST,
                               "Too Expensive", MB_OK);
                } else {
                    usergame->SetMoney(usergame->GetMoney() - BARLOW_TOLL_CENTS);
                    EndDialog(hDlg, TRUE);
                }
            } else {
                EndDialog(hDlg, TRUE);
            }
            break;
        case kAlternateRoute:
            *dlgInfo->which = 1;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

enum {
    kStatusOccupation = 0x10cc, kStatusOxenLabel = 0x10cf, kStatusClothingLabel,
    kStatusBulletsLabel, kStatusWheelsLabel, kStatusAxlesLabel, kStatusTonguesLabel,
    kStatusPreservedFoodLabel, kStatusPerishableFoodLabel, kStatusMoneyLabel,
    kStatusOxen, kStatusClothing, kStatusBullets, kStatusWheels, kStatusAxles,
    kStatusTongues, kStatusPreservedFood, kStatusPerishableFood, kStatusMoney,
    kStatusFirstName, kStatusFirstCondition = 0x10e6, kStatusRations = 0x10ec,
    kStatusPace = 0x10ee, kStatusWagonWeight, kRefreshStatus = WM_USER + 126
};
struct PartyStatusDlgInfo { DIBObj okUp, okDown; };
void InitPartyStatusDlg(HWND hDlg);
void UpdatePartyStatusDlg(HWND hDlg);

// Keep the modeless window in hNonModalChild2 for keyboard input.
// UpdateConditions posts kRefreshStatus when the party or its supplies change.
int far pascal PartyStatusDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    RECT dlgRect;
    PartyStatusDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalChild2 = hDlg;
        InitPartyStatusDlg(hDlg);
        UpdatePartyStatusDlg(hDlg);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (PartyStatusDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Status Dialog", &dlgRect);
        Main::hNonModalChild2 = 0;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) == CTLCOLOR_STATIC) {
            int id = GetWindowWord(LOWORD(lParam), GWW_ID);
            if (id != kStatusOccupation &&
                id != 0x10cd &&
                id != 0x10ce &&
                id != kStatusWagonWeight)
                SelectObject(wParam, Main::hSmallFont);
            else
                SelectObject(wParam, Main::hFont);
        } else
            SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (PartyStatusDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == BTN_OK)
                dlgInfo->okUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == BTN_OK)
                    dlgInfo->okDown.Display(dis->hDC);
            } else {
                // Restore the raised image on release.
                if (wParam == BTN_OK)
                    dlgInfo->okUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;

    case kRefreshStatus:
        UpdatePartyStatusDlg(hDlg);
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            // This modeless window closes without ending travel.
            DestroyWindow(hDlg);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// Restore the last position of the party status window. The OK button
// owns a pair of bitmaps, which stay loaded between inventory updates.
// UpdatePartyStatusDlg supplies the field contents each time travel
// reports a change.
void InitPartyStatusDlg(HWND hDlg)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    PartyStatusDlgInfo *dlgInfo;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Map the dialog before centering it. The stored location supplies
    // screen coordinates but the current font determines the size.
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc("Status Dialog", &newRect)) {
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);
    } else {
        SetWindowPos(hDlg, 0, newRect.left, newRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    }

    // The item labels and values occupy a contiguous run of control IDs.
    for (i = kStatusOccupation; i <= kStatusWagonWeight; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

    // The original allocation error still carries the Who Am I caption.
    dlgInfo = new PartyStatusDlgInfo;
    if (!dlgInfo) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);

    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}

enum { kPoundsSuffix = 955, kOxenLabel = 500, kClothingLabel,
       kWheelLabel = 503, kAxleLabel, kTongueLabel };
#define FIRST_RATION_STRING 80
#define FIRST_PACE_STRING   96
// Refresh the supplies and each occupied party slot while the status dialog stays open.
void UpdatePartyStatusDlg(HWND hDlg)
{
    int i;
    signed char text[100];
    // Supplies use a quantity and a weight. Show the team separately from its cargo.

    strcpy(text, "Occupation: ");
    LoadString(Main::hInstance, usergame->GetOccupationName(),
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusOccupation), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kOxenLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusOxenLabel), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetOxen(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kStatusOxen), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kClothingLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusClothingLabel), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetClothing(), text, 10);
    strcat(text, " (");
    itoa(usergame->GetClothing() * clothesweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusClothing), text);
    // Count an open box as a full one here. The wagon total counts only complete boxes.
    SetWindowText(GetDlgItem(hDlg, kStatusBulletsLabel), "Bullets:");
    memset(text, 0, sizeof text);
    itoa(usergame->GetBullets(), text, 10);
    strcat(text, " (");
    itoa(((usergame->GetBullets() + 19) / 20) * boxbulletsweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusBullets), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kWheelLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusWheelsLabel), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetWheels(), text, 10);
    strcat(text, " (");
    itoa(usergame->GetWheels() * wheelweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusWheels), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kAxleLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusAxlesLabel), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetAxles(), text, 10);
    strcat(text, " (");
    itoa(usergame->GetAxles() * axleweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusAxles), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kTongueLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusTonguesLabel), text);
    memset(text, 0, sizeof text);
    itoa(usergame->GetTongues(), text, 10);
    strcat(text, " (");
    itoa(usergame->GetTongues() * tongueweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusTongues), text);
    // Both food stocks are already measured in pounds.
    SetWindowText(GetDlgItem(hDlg, kStatusPreservedFoodLabel), OT_TEXT_STABLE_FOOD);
    memset(text, 0, sizeof text);
    itoa(usergame->GetFood(), text, 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusPreservedFood), text);

    SetWindowText(GetDlgItem(hDlg, kStatusPerishableFoodLabel), OT_TEXT_FRESH_FOOD);
    memset(text, 0, sizeof text);
    itoa(usergame->GetPerishableFood(), text, 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusPerishableFood), text);
    // The game keeps money in cents. Supply the dollar and cent fields separately.
    int argList[2];
    SetWindowText(GetDlgItem(hDlg, kStatusMoneyLabel), "Money:");
    memset(text, 0, sizeof text);
    strcpy(text, "$");
    argList[0] = usergame->GetMoney() / 100;
    argList[1] = usergame->GetMoney() % 100;
    wvsprintf(text + 1, "%4d.%02d", (LPSTR)argList);
    SetWindowText(GetDlgItem(hDlg, kStatusMoney), text);

    memset(text, 0, sizeof text);
    strcpy(text, OT_TEXT_WAGON_WEIGHT);
    itoa(usergame->GetWagonWeight(), (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusWagonWeight), text);
    // Name and condition controls occupy parallel ranges, one pair per traveler.
    for (i = 0; i < peoplemax; ++i) {
        if (strlen(usergame->GetName(i)) > 0) {
            memset(text, 0, sizeof text);
            strcpy(text, usergame->GetName(i));
            strcat(text, ": ");
            SetWindowText(GetDlgItem(hDlg, kStatusFirstName + i), text);
            memset(text, 0, sizeof text);
            LoadString(Main::hInstance, usergame->GetHealthWord(i), text, sizeof text);
            SetWindowText(GetDlgItem(hDlg, kStatusFirstCondition + i), text);
        } else {
            SetWindowText(GetDlgItem(hDlg, kStatusFirstName + i), "");
            SetWindowText(GetDlgItem(hDlg, kStatusFirstCondition + i), "");
        }
    }
    // Rations and pace are zero-based offsets into two consecutive sets of labels.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, usergame->GetRations() + FIRST_RATION_STRING, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kStatusRations), text);
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, usergame->GetPace() + FIRST_PACE_STRING, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kStatusPace), text);
}

// The rest dialog asks for the number of days to spend in camp.
// The edit field lies between the prompt and the unit label.
enum {
    kRestPrompt = 0x1194,
    kRestDays,
    kRestUnit
};

// The caller supplies a pointer to the number of days.
struct RestDlgInfo {
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    int *daysToRest;
};
// RestDlgInfo occupies 116 bytes in the Win16 build.

// Read the requested duration into the caller's daysToRest value.
// Closing the dialog ends the request. The travel window advances
// the simulation. Cancel writes zero to leave the date unchanged.
int far pascal RestDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    signed char text[5];
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    RestDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Rest Dialog", &newRect)) {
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

        for (i = kRestPrompt; i <= kRestUnit; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // The original reuses the Who Am I caption on allocation failure.
        dlgInfo = new RestDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WhoAmIDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);

        // The caller retains the result after the dialog resources are freed.
        dlgInfo->daysToRest = (int *)lParam;
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        GetClientRect(hDlg, &dlgRect);
        InvalidateRect(GetParent(hDlg), &dlgRect, TRUE);
        dlgInfo = (RestDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Rest Dialog", &dlgRect);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hFont);
        if (HIWORD(lParam) != CTLCOLOR_EDIT)
            return Main::hBackBrush;
        else
            return Main::hEditBrush;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RestDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == BTN_OK)
                dlgInfo->okUp.Display(dis->hDC);
            else if (wParam == BTN_CANCEL)
                dlgInfo->cancelUp.Display(dis->hDC);
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == BTN_OK)
                    dlgInfo->okDown.Display(dis->hDC);
                else if (wParam == BTN_CANCEL)
                    dlgInfo->cancelDown.Display(dis->hDC);
            } else {
                // Restore the raised image on release.
                if (wParam == BTN_OK)
                    dlgInfo->okUp.Display(dis->hDC);
                else if (wParam == BTN_CANCEL)
                    dlgInfo->cancelUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;
    // Cancel returns zero days through the same pointer as an accepted entry.
    case WM_COMMAND:
        dlgInfo = (RestDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case BTN_OK:
            memset(text, 0, sizeof(text));
            GetWindowText(GetDlgItem(hDlg, kRestDays), text, sizeof(text));
            *dlgInfo->daysToRest = atoi(text);
            EndDialog(hDlg, TRUE);
            break;
        case BTN_CANCEL:
            *dlgInfo->daysToRest = 0;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}


// The drop dialog pairs each kind of supply with a quantity field.
enum {
    kDropOk = 300, kDropCancel,
    kDropPrompt = 0x11f8, kDropQuantity, kDropItems, kDropYouHave, kDropNumber,
    kClothingItem, kBulletsItem, kWheelsItem, kAxlesItem, kTonguesItem, kFoodItem,
    kClothingCount = 0x1204, kBoxCount, kWheelCount, kAxleCount, kTongueCount, kFoodCount
};


struct DropDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
    int *daysToRest;
    DropInfo *dropInfo;
};
// DropDlgInfo occupies 120 bytes in the Win16 build.

int GetDropChoice(HWND hDlg, DropInfo *dropInfo);
void InitDropDlg(HWND hDlg, DropInfo *dropInfo);

// OK applies the inventory change. Cancel sets item to -1 so DoDrop skips the log.
int far pascal DropDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    RECT dlgRect;
    DropDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        InitDropDlg(hDlg, (DropInfo *)lParam);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (DropDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Drop Dialog", &dlgRect);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (HIWORD(lParam) != CTLCOLOR_EDIT) {
            if (id != kDropPrompt &&
                id != kDropItems &&
                id != kDropYouHave &&
                id != kDropNumber &&
                id != kDropQuantity &&
                id != kDropOk &&
                id != kDropCancel)
                SelectObject(wParam, Main::hSmallFont);
            else
                SelectObject(wParam, Main::hFont);
            return Main::hBackBrush;
        } else
            return Main::hEditBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (DropDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
                // Restore the raised image on release.
                if (wParam == kDropOk)
                    dlgInfo->okUp.Display(dis->hDC);
                else if (wParam == kDropCancel)
                    dlgInfo->cancelUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;
    // Only close on a valid quantity. The edit control also filters input as it changes.
    case WM_COMMAND:
        dlgInfo = (DropDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kDropOk:
            if (GetDropChoice(hDlg, dlgInfo->dropInfo))
                EndDialog(hDlg, TRUE);
            break;
        case kDropCancel:
            dlgInfo->dropInfo->item = -1;
            EndDialog(hDlg, TRUE);
            break;
        case kDropQuantity:
            if (HIWORD(lParam) == EN_UPDATE)
                FilterChars(hDlg, kDropQuantity);
            break;
        default:
            if (wParam >= kClothingItem && wParam <= kClothingCount - 1)
                SetFocus(GetDlgItem(hDlg, kDropQuantity));
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// Show each item the party can discard alongside its current stock.
// The caller owns the DropInfo record. Keep a pointer to that record
// while this dialog is open.
//
// Clothing and spare parts use individual counts. Ammunition uses boxes.
void InitDropDlg(HWND hDlg, DropInfo *dropInfo)
{
    int i;
    int dlgXUnit, dlgYUnit;
    signed char text[100];
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    DropDlgInfo *dlgInfo;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Use the saved screen position when available.
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc("Drop Dialog", &newRect)) {
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);
    } else {
        SetWindowPos(hDlg, 0, newRect.left, newRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    }

    // The two buttons lie outside the range of item IDs.
    for (i = kDropPrompt; i <= kFoodCount; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kDropCancel, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kDropOk, dlgXUnit, dlgYUnit);

// TRVDLG.CPP, lines 910-967. Display supplies and their weights.
    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 501, text, sizeof(text));
    strcat(text, " (");
    itoa(3, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kClothingItem), text);
    memset(text, 0, sizeof(text));
    itoa(usergame->GetClothing(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kClothingCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 502, text, sizeof(text));
    strcat(text, " (");
    itoa(2, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kBulletsItem), text);
    memset(text, 0, sizeof(text));
    itoa((usergame->GetBullets() + 19) / 20, text, 10);
    SetWindowText(GetDlgItem(hDlg, kBoxCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 503, text, sizeof(text));
    strcat(text, " (");
    itoa(40, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kWheelsItem), text);
    memset(text, 0, sizeof(text));
    itoa(usergame->GetWheels(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kWheelCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 504, text, sizeof(text));
    strcat(text, " (");
    itoa(70, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kAxlesItem), text);
    memset(text, 0, sizeof(text));
    itoa(usergame->GetAxles(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kAxleCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 505, text, sizeof(text));
    strcat(text, " (");
    itoa(50, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kTonguesItem), text);
    memset(text, 0, sizeof(text));
    itoa(usergame->GetTongues(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kTongueCount), text);

    strcpy(text, "Food");
    SetWindowText(GetDlgItem(hDlg, kFoodItem), text);
    memset(text, 0, sizeof(text));
    itoa(usergame->GetTotalFood(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kFoodCount), text);

    // GetDropChoice reads at most four digits plus a terminator.
    PostMessage(GetDlgItem(hDlg, kDropQuantity), EM_LIMITTEXT, 4, 0);

    // The error message still carries the Who Am I dialog caption.
    dlgInfo = new DropDlgInfo;
    if (!dlgInfo) {
        MessageBox(GetParent(hDlg),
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
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    SetFocus(GetDlgItem(hDlg, kDropQuantity));
    SendMessage(hDlg, DM_SETDEFID, kDropOk, 0);
}

// Explain why the party cannot discard the requested quantity.
// The names start with oxen at resource 500, so the first choice in
// this dialog, clothing, has index one.
//
// Convert just the inserted name to lowercase for use in the sentence.
void DropErrorMessage(unsigned int supplytype, HWND hDlg)
{
    signed char text[100];

    strcpy(text, OT_TEXT_DROP_LIMIT);
    signed char *secondhalf = text + strlen(text);
    LoadString(Main::hInstance, 500 + supplytype, secondhalf, sizeof text - strlen(text));
    AnsiLower(secondhalf);
    strcat(text, ".");
    OTMessageBox(hDlg, text, (const signed char *)OT_TEXT_DROP_LIMIT_TITLE, 0);
}

enum { kDropClothing, kDropBullets, kDropWheels, kDropAxles, kDropTongues, kDropFood };

// Remove the selected supplies when the party has enough.
// Return FALSE to let the player correct an invalid request.
// The caller logs a change only when the returned item is positive.
int GetDropChoice(HWND hDlg, DropInfo *dropInfo)
{
    int num;
    int item;
    BOOL retval = TRUE;
    signed char amount[5];

    // A blank quantity converts to zero.
    GetWindowText(GetDlgItem(hDlg, kDropQuantity), amount, sizeof(amount));
    num = atoi(amount);

    // The six radio buttons correspond to the item order above.
    item = 0;
    while (item < 6 &&
           !SendMessage(GetDlgItem(hDlg, kClothingItem + item), BM_GETCHECK, 0, 0))
        ++item;

    // The error strings have an extra entry for oxen at the start.
    switch (item) {

    case kDropClothing:
        if (num > usergame->GetClothing()) {
            DropErrorMessage(kDropClothing + 1, hDlg);
            retval = FALSE;
        } else {
            usergame->SetClothing(usergame->GetClothing() - num);
        }
        break;

    case kDropBullets: {
        if (num > (usergame->GetBullets() + 19) / 20) {
            DropErrorMessage(kDropBullets + 1, hDlg);
            retval = FALSE;
        } else if (num == (usergame->GetBullets() + 19) / 20) {
            // The last box can contain fewer than twenty rounds.
            usergame->SetBullets(0);
        } else {
            // Otherwise every discarded box is full.
            usergame->SetBullets(usergame->GetBullets() - num * 20);
        }
        break;
    }
    case kDropWheels:
        if (num > usergame->GetWheels()) {
            DropErrorMessage(kDropWheels + 1, hDlg);
            retval = FALSE;
        } else {
            usergame->SetWheels(usergame->GetWheels() - num);
        }
        break;

    case kDropAxles:
        if (num > usergame->GetAxles()) {
            DropErrorMessage(kDropAxles + 1, hDlg);
            retval = FALSE;
        } else {
            usergame->SetAxles(usergame->GetAxles() - num);
        }
        break;

    case kDropTongues:
        if (num > usergame->GetTongues()) {
            DropErrorMessage(kDropTongues + 1, hDlg);
            retval = FALSE;
        } else {
            usergame->SetTongues(usergame->GetTongues() - num);
        }
        break;

    case kDropFood:
        int perishableFood;
        if (num > usergame->GetTotalFood()) {
            DropErrorMessage(kDropFood + 1, hDlg);
            retval = FALSE;
        } else {
            // Use perishable food first. The dialog reports the remaining quantity.
            if ((perishableFood = usergame->GetPerishableFood()) > 0) {
                if (perishableFood > num) {
                    usergame->SetPerishableFood(usergame->GetPerishableFood() - num);
                } else {
                    num -= usergame->GetPerishableFood();
                    usergame->SetPerishableFood(0);
                    usergame->SetFood(usergame->GetFood() - num);
                }
            } else {
                usergame->SetFood(usergame->GetFood() - num);
            }
        }
        break;

    default:
        if (num > 0) {
            OTMessageBox(hDlg, OT_TEXT_PICK_ITEM, "", MB_OK);
            retval = FALSE;
        }
        break;
    }

    if (item >= 0 && item < 6 && num > 0)
        dropInfo->item = item + 1;
    else
        dropInfo->item = -1;
    dropInfo->qty = num;

    return retval;
}

enum {
    kFilling = 0xfd7, kMeager, kBare,
    kFillingLabel = 0x1231, kMeagerLabel = 0x1233, kBareLabel = 0x1235,
    kFillingUpDIB = 0x100d, kFillingDownDIB, kMeagerUpDIB = 0x1010,
    kMeagerDownDIB, kBareUpDIB = 0x1013, kBareDownDIB
};
// Return the new ration level through the caller's result pointer.
int far pascal ChangeRationsDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    struct RationsDlgInfo {
        int *which;
        DIBObj fillingUpDIB;
        DIBObj fillingDownDIB;
        DIBObj meagerUpDIB;
        DIBObj meagerDownDIB;
        DIBObj bareUpDIB;
        DIBObj bareDownDIB;
        DIBObj cancelUp, cancelDown;
    };
    RationsDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Rations Dialog", &newRect)) {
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

        for (i = kFillingUpDIB; i <= kBareLabel; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        // The allocation message uses the Trail Divides caption.
        dlgInfo = new RationsDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", MB_OK);
            PostQuitMessage(0);
            // The original falls through to the initialization below.
        }
        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->fillingUpDIB.LoadRes(Main::hInstance, kFillingUpDIB);
        dlgInfo->fillingDownDIB.LoadRes(Main::hInstance, kFillingDownDIB);
        dlgInfo->meagerUpDIB.LoadRes(Main::hInstance, kMeagerUpDIB);
        dlgInfo->meagerDownDIB.LoadRes(Main::hInstance, kMeagerDownDIB);
        dlgInfo->bareUpDIB.LoadRes(Main::hInstance, kBareUpDIB);
        dlgInfo->bareDownDIB.LoadRes(Main::hInstance, kBareDownDIB);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        // The caller keeps the result. The dialog owns the four pairs of button images.
        dlgInfo->which = (int *)lParam;
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (RationsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Rations Dialog", &dlgRect);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (id == kFillingLabel ||
            id == kMeagerLabel ||
            id == kBareLabel)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return (BOOL)Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RationsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kFilling:
                dlgInfo->fillingUpDIB.Display(dis->hDC);
                break;
            case kMeager:
                dlgInfo->meagerUpDIB.Display(dis->hDC);
                break;
            case kBare:
                dlgInfo->bareUpDIB.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kFilling:
                    dlgInfo->fillingDownDIB.Display(dis->hDC);
                    break;
                case kMeager:
                    dlgInfo->meagerDownDIB.Display(dis->hDC);
                    break;
                case kBare:
                    dlgInfo->bareDownDIB.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case kFilling:
                    dlgInfo->fillingUpDIB.Display(dis->hDC);
                    break;
                case kMeager:
                    dlgInfo->meagerUpDIB.Display(dis->hDC);
                    break;
                case kBare:
                    dlgInfo->bareUpDIB.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    // Return a ration level for the simulation, or -1 to keep the current setting.
    case WM_COMMAND:
        dlgInfo = (RationsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kFilling:
            *dlgInfo->which = filling;
            EndDialog(hDlg, TRUE);
            break;
        case kMeager:
            *dlgInfo->which = meager;
            EndDialog(hDlg, TRUE);
            break;
        case kBare:
            *dlgInfo->which = barebones;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

enum { kSteady = 0xfde, kStrenuous, kGrueling,
       kSteadyLabel = 0x1263, kStrenuousLabel = 0x1265, kGruelingLabel = 0x1267,
       kSteadyUpDIB = 0x1022, kSteadyDownDIB, kStrenuousUpDIB = 0x1025,
       kStrenuousDownDIB, kGruelingUpDIB = 0x1028, kGruelingDownDIB };
// Return the selected pace or -1 when the player cancels.
int far pascal ChangePaceDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    struct PaceDlgInfo {
        int *which;
        DIBObj steadyUpDIB;
        DIBObj steadyDownDIB;
        DIBObj strenuousUpDIB;
        DIBObj strenuousDownDIB;
        DIBObj gruelingUpDIB;
        DIBObj gruelingDownDIB;
        DIBObj cancelUp, cancelDown;
    };
    PaceDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Pace Dialog", &newRect)) {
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

        for (i = kSteadyUpDIB; i <= kGruelingLabel; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        // The allocation message uses the Trail Divides caption.
        dlgInfo = new PaceDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", MB_OK);
            PostQuitMessage(0);
            // The original falls through to the initialization below.
        }
        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->steadyUpDIB.LoadRes(Main::hInstance, kSteadyUpDIB);
        dlgInfo->steadyDownDIB.LoadRes(Main::hInstance, kSteadyDownDIB);
        dlgInfo->strenuousUpDIB.LoadRes(Main::hInstance, kStrenuousUpDIB);
        dlgInfo->strenuousDownDIB.LoadRes(Main::hInstance, kStrenuousDownDIB);
        dlgInfo->gruelingUpDIB.LoadRes(Main::hInstance, kGruelingUpDIB);
        dlgInfo->gruelingDownDIB.LoadRes(Main::hInstance, kGruelingDownDIB);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);

        dlgInfo->which = (int *)lParam;
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Pace Dialog", &dlgRect);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (id == kSteadyLabel ||
            id == kStrenuousLabel ||
            id == kGruelingLabel)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return (BOOL)Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kSteady:
                dlgInfo->steadyUpDIB.Display(dis->hDC);
                break;
            case kStrenuous:
                dlgInfo->strenuousUpDIB.Display(dis->hDC);
                break;
            case kGrueling:
                dlgInfo->gruelingUpDIB.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kSteady:
                    dlgInfo->steadyDownDIB.Display(dis->hDC);
                    break;
                case kStrenuous:
                    dlgInfo->strenuousDownDIB.Display(dis->hDC);
                    break;
                case kGrueling:
                    dlgInfo->gruelingDownDIB.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case kSteady:
                    dlgInfo->steadyUpDIB.Display(dis->hDC);
                    break;
                case kStrenuous:
                    dlgInfo->strenuousUpDIB.Display(dis->hDC);
                    break;
                case kGrueling:
                    dlgInfo->gruelingUpDIB.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    // Return the pace used by the simulation. Cancel preserves the current setting.
    case WM_COMMAND:
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kSteady:
            *dlgInfo->which = steady;
            EndDialog(hDlg, TRUE);
            break;
        case kStrenuous:
            *dlgInfo->which = strenuous;
            EndDialog(hDlg, TRUE);
            break;
        case kGrueling:
            *dlgInfo->which = grueling;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// The talk window shows the speaker portrait and a speech balloon.
// CD editions also offer Play and Stop controls for the narration.
//
// The dialog owns all of these images. The saved speaker index is
// still needed after the window has been drawn, when Play retrieves
// the name of the recording for the current landmark.

struct TalkDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
    DIBObj balloon, figure;
    long which;
};
// TalkDlgInfo occupies 228 bytes in the Win16 build.

enum { kTalkDescription = 4720 };

// DoTalk passes the current speaker index in lParam. Reuse the text
// buffer for the speaker's name, the dialogue and the recording name.
int far pascal TalkDlgProc(HWND hDlg, unsigned short iMsg,
                           unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;
    signed char text[500];
    HDC hDC;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    PAINTSTRUCT ps;
    TalkDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return FALSE;

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Talk Dialog", &newRect)) {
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

        if (Main::cdROMversion) {
            MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, kTalkDescription, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // Both CD and disk versions use the same speech balloon.
        dlgInfo = new TalkDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "TalkDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        memset(dlgInfo, 0, sizeof(*dlgInfo));

        // Use the landmark record to choose the portrait for this speaker.
        dlgInfo->balloon.LoadRes(Main::hSuppInst, 4722);
        dlgInfo->figure.LoadRes(Main::hSuppInst, 4721);
        dlgInfo->figure.LoadDIB(Main::hSuppInst, landmark->GetTalkerBmpID((short)lParam), 0, 0, 0, 0);
        dlgInfo->which = lParam;
        LoadString(Main::hSuppInst, landmark->GetTalkerNameID((short)lParam),
                   text, sizeof text);
        SetWindowText(hDlg, text);
        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, landmark->GetTalkerTextID((short)lParam),
                   text, sizeof text);
        SetWindowText(GetDlgItem(hDlg, kTalkDescription), text);

        if (Main::cdROMversion) {
            dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
            dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
            dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
            dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);

        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (TalkDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Talk Dialog", &dlgRect);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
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
        if (HIWORD(lParam) == CTLCOLOR_STATIC)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        dlgInfo = (TalkDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->figure.Display(hDC);
        dlgInfo->balloon.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (TalkDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kPlay:
                dlgInfo->playUp.Display(dis->hDC);
                break;
            case kStop:
                dlgInfo->stopUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kPlay:
                    dlgInfo->playDown.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case kPlay:
                    dlgInfo->playUp.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopUp.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        dlgInfo = (TalkDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kPlay:
            if (Main::cdROMversion && Main::soundOn) {
                memset(text, 0, 20);
                LoadString(Main::hSuppInst,
                           landmark->GetTalkerWaveID((short)dlgInfo->which),
                           text, 19);
                OpenMCI(Main::hNonModalDlg, text);
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::cdROMversion && Main::soundOn)
                StopMCI();
            break;
        case BTN_OK:
            if (Main::cdROMversion && Main::soundOn)
                CloseMCI();
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }

    return FALSE;
}

// TRVDLG.CPP. Trail events and grave inscriptions.
// The event resource numbers also identify the handlers in RNDEVENT.CPP.

enum TrailEventId { kPartyDeathEvent = 1, kOxDeathEvent = 2, kWellAgainEvent = 3, kEatAnOxEvent = 4, kBlizzardEvent = 5, kDustStormEvent = 6, kFogEvent = 7, kFoundFruitEvent = 8, kNoWaterEvent = 9,
    kSickOxEvent = 10, kThunderstormEvent = 11, kGraveSiteEvent = 12, kAbandonedWagonEvent = 13, kBadWaterEvent = 14, kBrokenArmEvent = 15, kBrokenLegEvent = 16, kBrokenAxleEvent = 17, kBrokenTongueEvent = 18,
    kBrokenWheelEvent = 19, kHailEvent = 20, kImpassableTrailEvent = 21, kIndianHelpEvent = 22, kLostOxEvent = 23, kLostPersonEvent = 24, kLostTrailEvent = 25, kNoGrassEvent = 26, kRoughTrailEvent = 27,
    kSnakeBiteEvent = 28, kSnowBoundEvent = 29, kSpoiledMeatEvent = 30, kWrongTrailEvent = 31, kWagonFireEvent = 32, kThiefEvent = 33, kSickPersonEvent = 34 };

enum { kEventGuide = 314, kEventText = 0x12c1 };

struct EventDlgInfo {
    DIBObj yesUp, yesDown, noUp, noDown;
    DIBObj okUp, okDown, guideUp, guideDown;
    DIBObj image;
};
// EventDlgInfo occupies 252 bytes in the Win16 build.


int far pascal GuideDlgProc(HWND, unsigned short, unsigned short, long);
void InitEventDlg(HWND hDlg);
void PaintEventDlg(HWND hDlg);

// Return the selected response to the event handler. On close, save the
// window position and release the event artwork and sounds.
int far pascal EventDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam)
{
    // Keep the last position even when a longer event has resized
    // the dialog to make room for the full description.
    RECT dlgRect;

    // WM_DESTROY releases the images loaded by InitEventDlg.
    EventDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return FALSE;

    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        InitEventDlg(hDlg);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        if (Main::musicOn) {
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        }
        if (Main::soundOn)
            sndPlaySound(0, 0);
        if (hSoundRes) {
            UnlockResource(hSoundRes);
            FreeResource(hSoundRes);
        }
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Event Dialog", &dlgRect);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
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
        if (HIWORD(lParam) == CTLCOLOR_STATIC)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        PaintEventDlg(hDlg);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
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
            case kEventGuide:
                dlgInfo->guideUp.Display(dis->hDC);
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
                case kEventGuide:
                    dlgInfo->guideDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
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
                case kEventGuide:
                    dlgInfo->guideUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_YES:
            currentevent.answer = IDYES;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_NO:
            currentevent.answer = IDNO;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_OK:
            if (usergame->PeopleCount() == 0)
                // Finish the event before the parent displays the death screen.
                PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0);
            EndDialog(hDlg, TRUE);
            break;
        case kEventGuide: {
            DLGPROC dlgProcInstance = MakeProcInstance(
                (FARPROC)GuideDlgProc,
                Main::hInstance);
            DialogBoxParam(Main::hSuppInst, MAKEINTRESOURCE(250),
                           hDlg, dlgProcInstance,
                           currentevent.guidebookpage);
            FreeProcInstance(dlgProcInstance);
            break; }
        }
        return TRUE;
    }
    return FALSE;
}

// Use the saved position when it still fits on screen. The event record
// supplies the title, illustration, sound and choice of response buttons.
// Longer descriptions also move the OK button down.
void InitEventDlg(HWND hDlg)
{
    // Dialog base units follow the system font.
    int dlgXUnit, dlgYUnit;
    signed char text[150];
    RECT parentRect, dlgRect, ctlRect, newRect;
    POINT centerPt;
    EventDlgInfo *dlgInfo;

    // Determine the size before applying the saved position.
    // The saved rectangle supplies only the upper left corner.
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);

    // Center the first event over its parent window.
    if (!GetLastDlgLoc("Event Dialog", &newRect)) {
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

    // Each event uses a subset of the same four buttons.
    MapDlgControl(hDlg, kEventText, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kEventGuide, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);

    if (currentevent.extralines > 0) {
        // Each additional line reserves sixteen pixels.
        GetWindowRect(hDlg, &dlgRect);
        dlgRect.bottom += currentevent.extralines * 16;
        SetWindowPos(hDlg, 0, dlgRect.left, dlgRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        // Keep the button ten pixels above the new bottom edge.
        GetClientRect(hDlg, &dlgRect);

        int btnHeight;
        GetWindowRect(GetDlgItem(hDlg, BTN_OK), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);
        btnHeight = Height(ctlRect);
        ctlRect.top = Height(dlgRect) - (btnHeight + 10);
        ctlRect.bottom = ctlRect.top + btnHeight;
        SetWindowPos(GetDlgItem(hDlg, BTN_OK), 0, ctlRect.left, ctlRect.top,
                     Width(ctlRect), Height(ctlRect), SWP_NOZORDER);

        GetWindowRect(GetDlgItem(hDlg, kEventText), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);
        ctlRect.bottom = Height(dlgRect) - (btnHeight + 15);
        SetWindowPos(GetDlgItem(hDlg, kEventText), 0, ctlRect.left, ctlRect.top,
                     Width(ctlRect), Height(ctlRect), SWP_NOZORDER);
    }

    LoadString(Main::hInstance, currentevent.eventnamestring,
               text, sizeof text);
    SetWindowText(hDlg, text);
    SetWindowText(GetDlgItem(hDlg, kEventText), currentevent.summary);

    // The background artwork and button images share the dialog lifetime.
    dlgInfo = new EventDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", 0);
        PostQuitMessage(0);
    }
    dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
    dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
    dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
    dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->guideUp.LoadRes(Main::hInstance, 0x2836);
    dlgInfo->guideDown.LoadRes(Main::hInstance, 0x2837);

    if (currentevent.eventID == kPartyDeathEvent)
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c3);
    else
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c0);
    dlgInfo->image.LoadDIB(Main::hSuppInst, (unsigned short)currentevent.bigbmp, 0, 0, 0, 0);

    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    if (Main::musicOn && currentevent.midiID) {
        if (Main::cdROMversion != 0) {
            // CD audio uses the selected resource string as a filename.
            CloseMCI();
            hSoundRes = 0;

            if (currentevent.eventID == kPartyDeathEvent)
                LoadString((HINSTANCE)Main::hInstance, 0x4ba, text, 0x13);
            else
                LoadString((HINSTANCE)Main::hInstance, 0x4bb, text, 0x13);
            OpenMCI(hDlg, text);
            PlayMCI();
        } else {
            CloseMidi();
            hSoundRes = 0;
            if (currentevent.eventID == kPartyDeathEvent)
                OpenMidi(hDlg, "dirge.mid");
            else
                OpenMidi(hDlg, "bury.mid");
            PlayMidi(0);
        }
    } else if (Main::soundOn && currentevent.digiID) {
        // Stop the previous sound before locking the next one.
        sndPlaySound(0, 0);
        hSoundRes = LoadResource((HINSTANCE)Main::hInstance,
                                 FindResource((HINSTANCE)Main::hInstance,
                                              (LPCSTR)currentevent.digiID,
                                              RT_RCDATA));
        if (hSoundRes != 0) {
            sndRes = (LPSTR)LockResource(hSoundRes);
            sndPlaySound(sndRes, SND_ASYNC | SND_MEMORY);
        }
    } else {
        // No resource needs to be unlocked when the dialog closes.
        hSoundRes = 0;
    }

    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}

// Paint the event picture. At a grave site, overlay the name and
// epitaph from the grave record in the space on the headstone.
//
// The first pass draws the shadow. The black lettering is shifted
// one pixel up and left, so the shadow remains visible along the
// lower and right edges.
void PaintEventDlg(HWND hDlg)
{
    HDC hDC;
    signed char text[100];
    RECT rect;
    PAINTSTRUCT ps;
    EventDlgInfo *dlgInfo;

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, FALSE);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
    dlgInfo->image.Display(hDC);

    if (currentevent.eventID == kGraveSiteEvent) {
        memset(text, 0, sizeof(text));
        strcpy(text, OT_TEXT_EPITAPH);
        grave->GetName(text + strlen(text));
        strcat(text, "\n\n");
        grave->GetEpitaph(text + strlen(text));
        rect.top = 40;
        rect.left = 85;
        rect.bottom = 170;
        rect.right = 210;
        SetBkMode(hDC, TRANSPARENT);
        SelectObject(hDC, Main::hSmallFont);
        SetTextColor(hDC, RGB(128, 128, 0));
        DrawText(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
        --rect.left; --rect.top;
        SetTextColor(hDC, RGB(0, 0, 0));
        DrawText(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
    }

    EndPaint(hDlg, &ps);
}


int far pascal RiverMethodExpDlgProc(HWND, unsigned short, unsigned short, long);
enum {
    kRiverDescription = 0x1162, kFord = 0x1168, kCaulk, kFerry, kGuide, kWait,
    kExplain = 305, kCancel = BTN_CANCEL,
    kFordUp = 0x280b, kFordDown, kCaulkUp = 0x280e, kCaulkDown,
    kFerryUp = 0x2811, kFerryDown, kGuideUp = 0x2814, kGuideDown,
    kWaitUp = 0x2824, kWaitDown, kExplainUp = 0x2808, kExplainDown
};

// Return the chosen crossing through *which. Cancel writes -1.
int far pascal RiverMethodDlgProc(HWND hDlg, unsigned short iMsg,
                                  unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect;
    POINT centerPt;
    signed char text[200];
    signed char numStr[20];
    struct RiverMethodDlgInfo {
        short *which;
        DIBObj fordUp;
        DIBObj fordDown;
        DIBObj caulkUp;
        DIBObj caulkDown;
        DIBObj ferryUp;
        DIBObj ferryDown;
        DIBObj indianUp;
        DIBObj indianDown;
        DIBObj waitUp;
        DIBObj waitDown;
        DIBObj explainUp;
        DIBObj explainDown;
        DIBObj cancelUp, cancelDown;
    };
    RiverMethodDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgInfo = new RiverMethodDlgInfo;
        if (!dlgInfo) {
            PostQuitMessage(0);
            return FALSE;
        }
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

        for (i = kRiverDescription; i <= kWait; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kExplain, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
        dlgInfo->which = (short *)lParam;

        dlgInfo->fordUp.LoadRes(Main::hInstance, kFordUp);
        dlgInfo->fordDown.LoadRes(Main::hInstance, kFordDown);
        dlgInfo->caulkUp.LoadRes(Main::hInstance, kCaulkUp);
        dlgInfo->caulkDown.LoadRes(Main::hInstance, kCaulkDown);
        dlgInfo->ferryUp.LoadRes(Main::hInstance, kFerryUp);
        dlgInfo->ferryDown.LoadRes(Main::hInstance, kFerryDown);
        dlgInfo->indianUp.LoadRes(Main::hInstance, kGuideUp);
        dlgInfo->indianDown.LoadRes(Main::hInstance, kGuideDown);
        dlgInfo->waitUp.LoadRes(Main::hInstance, kWaitUp);
        dlgInfo->waitDown.LoadRes(Main::hInstance, kWaitDown);
        dlgInfo->explainUp.LoadRes(Main::hInstance, kExplainUp);
        dlgInfo->explainDown.LoadRes(Main::hInstance, kExplainDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        // Both versions clear numStr but append each number directly to text.
        memset(text, 0, sizeof text);
        memset(numStr, 0, sizeof numStr);
        GetWindowText(GetDlgItem(hDlg, kRiverDescription), text, sizeof text - 1);
        itoa(landmark->GetRiverWidth(), text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_WIDTH, sizeof text - strlen(text) - 1);
        itoa(landmark->GetRiverDepth() / 10, text + strlen(text), 10);
        strncat(text, ".", sizeof text - strlen(text) - 1);
        itoa(landmark->GetRiverDepth() % 10, text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_DEPTH, sizeof text - strlen(text) - 1);
        SetWindowText(GetDlgItem(hDlg, kRiverDescription), text);

        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, landmark->GetName(), text, sizeof text - 1);
        SetWindowText(hDlg, text);

        return FALSE;

    case WM_DESTROY:
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hSmallFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kFord:
                dlgInfo->fordUp.Display(dis->hDC);
                break;
            case kCaulk:
                dlgInfo->caulkUp.Display(dis->hDC);
                break;
            case kFerry:
                dlgInfo->ferryUp.Display(dis->hDC);
                break;
            case kGuide:
                dlgInfo->indianUp.Display(dis->hDC);
                break;
            case kWait:
                dlgInfo->waitUp.Display(dis->hDC);
                break;
            case kExplain:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
            case kCancel:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                // Use the pressed image only while the button is held.
                switch (wParam) {
                case kFord:
                    dlgInfo->fordDown.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkDown.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryDown.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianDown.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitDown.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case kCancel:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case kFord:
                    dlgInfo->fordUp.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkUp.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryUp.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianUp.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitUp.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                case kCancel:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kFord:
            *dlgInfo->which = ford;
            EndDialog(hDlg, TRUE);
            break;
        case kCaulk:
            *dlgInfo->which = caulk;
            EndDialog(hDlg, TRUE);
            break;
        case kFerry:
            *dlgInfo->which = ferry;
            EndDialog(hDlg, TRUE);
            break;
        case kGuide:
            *dlgInfo->which = guide;
            EndDialog(hDlg, TRUE);
            break;
        case kWait:
            *dlgInfo->which = waitandsee;
            EndDialog(hDlg, TRUE);
            break;
        case kExplain:
            DLGPROC dlgProcInst;

            // The explanation leaves the current choice unchanged.
            dlgProcInst = MakeProcInstance((FARPROC)RiverMethodExpDlgProc, Main::hInstance);
            DialogBox(Main::hInstance, MAKEINTRESOURCE(238),
                      hDlg, dlgProcInst);
            FreeProcInstance(dlgProcInst);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, FALSE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

enum { kFirstExplanation = 0x116d, kLastExplanation = 0x1171 };

// Explain the five crossing methods. OK returns to the chooser.
int far pascal RiverMethodExpDlgProc(HWND hDlg, unsigned short iMsg,
                                     unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect;
    POINT centerPt;
    struct RiverMethodExpDlgInfo {
        DIBObj okUp, okDown;
    };
    RiverMethodExpDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));

        dlgInfo = new RiverMethodExpDlgInfo;
        if (!dlgInfo) {
            PostQuitMessage(0);
            return FALSE;
        }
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

        for (i = kFirstExplanation; i <= kLastExplanation; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (RiverMethodExpDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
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
        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hSmallFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodExpDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                // Draw the pressed OK button until release.
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            EndDialog(hDlg, FALSE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
