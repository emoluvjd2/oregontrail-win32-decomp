// TRVDLG.CPP. Dialogs opened during travel.
#include "trvhelp.h"
#include "gamevars.h"
#include "landmark.h"
#include "trail/route.h"
#include "oregon.h"
#include "travel.h"
#include <string.h>
#include <stdlib.h>
#if __BORLANDC__ >= 0x500
#include "dialognum.h"
#endif
#ifdef OTWIN_GROUPED
// The event dialog owns the locked sound resource until it closes.
HGLOBAL hSoundRes;
LPSTR sndRes;
#endif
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
#ifndef OTWIN_GROUPED
    CHECK_DIALOG_SIZE(RouteDlgInfo, 116);
#endif

    RouteDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
#include "trvinit.inl"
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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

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
#include "trvpaint.inl"

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "trvdraw.inl"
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
            if (Route::landmark->GetNextLandmark(0) == barlow_toll_road) {
                if (Game::usergame->GetMoney() < BARLOW_TOLL_CENTS) {
                    MessageBox(hDlg,
                               OT_TEXT_TOLL_COST,
                               "Too Expensive", MB_OK);
                } else {
                    Game::usergame->SetMoney(Game::usergame->GetMoney() - BARLOW_TOLL_CENTS);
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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "trvpaint.inl"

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
#include "trvdraw.inl"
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
    LoadString(Main::hInstance, Game::usergame->GetOccupationName(),
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusOccupation), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kOxenLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusOxenLabel), text);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetOxen(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kStatusOxen), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kClothingLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusClothingLabel), text);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetClothing(), text, 10);
    strcat(text, " (");
    itoa(Game::usergame->GetClothing() * clothesweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusClothing), text);
    // Count an open box as a full one here. The wagon total counts only complete boxes.
    SetWindowText(GetDlgItem(hDlg, kStatusBulletsLabel), "Bullets:");
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetBullets(), text, 10);
    strcat(text, " (");
    itoa(((Game::usergame->GetBullets() + 19) / 20) * boxbulletsweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusBullets), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kWheelLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusWheelsLabel), text);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetWheels(), text, 10);
    strcat(text, " (");
    itoa(Game::usergame->GetWheels() * wheelweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusWheels), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kAxleLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusAxlesLabel), text);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetAxles(), text, 10);
    strcat(text, " (");
    itoa(Game::usergame->GetAxles() * axleweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusAxles), text);

    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, kTongueLabel, text, sizeof text);
    strcat(text, ":");
    SetWindowText(GetDlgItem(hDlg, kStatusTonguesLabel), text);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetTongues(), text, 10);
    strcat(text, " (");
    itoa(Game::usergame->GetTongues() * tongueweight, (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    strcat(text, ")");
    SetWindowText(GetDlgItem(hDlg, kStatusTongues), text);
    // Both food stocks are already measured in pounds.
    SetWindowText(GetDlgItem(hDlg, kStatusPreservedFoodLabel), OT_TEXT_STABLE_FOOD);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetFood(), text, 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusPreservedFood), text);

    SetWindowText(GetDlgItem(hDlg, kStatusPerishableFoodLabel), OT_TEXT_FRESH_FOOD);
    memset(text, 0, sizeof text);
    itoa(Game::usergame->GetPerishableFood(), text, 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusPerishableFood), text);
    // The game keeps money in cents. Supply the dollar and cent fields separately.
    int argList[2];
    SetWindowText(GetDlgItem(hDlg, kStatusMoneyLabel), "Money:");
    memset(text, 0, sizeof text);
    strcpy(text, "$");
    argList[0] = Game::usergame->GetMoney() / 100;
    argList[1] = Game::usergame->GetMoney() % 100;
    wvsprintf(text + 1, "%4d.%02d", (LPSTR)argList);
    SetWindowText(GetDlgItem(hDlg, kStatusMoney), text);

    memset(text, 0, sizeof text);
    strcpy(text, OT_TEXT_WAGON_WEIGHT);
    itoa(Game::usergame->GetWagonWeight(), (LPSTR)text + strlen(text), 10);
    LoadString(Main::hInstance, kPoundsSuffix,
               (LPSTR)text + strlen(text), sizeof text - strlen(text));
    SetWindowText(GetDlgItem(hDlg, kStatusWagonWeight), text);
    // Name and condition controls occupy parallel ranges, one pair per traveler.
    for (i = 0; i < peoplemax; ++i) {
        if (strlen(Game::usergame->GetName(i)) > 0) {
            memset(text, 0, sizeof text);
            strcpy(text, Game::usergame->GetName(i));
            strcat(text, ": ");
            SetWindowText(GetDlgItem(hDlg, kStatusFirstName + i), text);
            memset(text, 0, sizeof text);
            LoadString(Main::hInstance, Game::usergame->GetHealthWord(i), text, sizeof text);
            SetWindowText(GetDlgItem(hDlg, kStatusFirstCondition + i), text);
        } else {
            SetWindowText(GetDlgItem(hDlg, kStatusFirstName + i), "");
            SetWindowText(GetDlgItem(hDlg, kStatusFirstCondition + i), "");
        }
    }
    // Rations and pace are zero-based offsets into two consecutive sets of labels.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, Game::usergame->GetRations() + FIRST_RATION_STRING, text, sizeof text);
    SetWindowText(GetDlgItem(hDlg, kStatusRations), text);
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, Game::usergame->GetPace() + FIRST_PACE_STRING, text, sizeof text);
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
typedef char RestDlgSize[sizeof(RestDlgInfo) == 116 ? 1 : -1];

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
#include "trvinit.inl"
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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "trvpaint.inl"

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
#include "trvdraw.inl"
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

#include "trail/trvdlg.h"

struct DropDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
    int *daysToRest;
    DropInfo *dropInfo;
};
typedef char DropDlgSize[sizeof(DropDlgInfo) == 120 ? 1 : -1];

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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "trvpaint.inl"

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
#if __BORLANDC__ == 0x410
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
#else
        int id;
        id = GetWindowWord(LOWORD(lParam), GWW_ID);
#endif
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
#include "trvdraw.inl"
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

#include "trail/drop_fields.inl"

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
#include "trail/drop_choice.inl"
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
#include "trail/rations.h"
    RationsDlgInfo *dlgInfo;
#ifndef OTWIN_GROUPED
    CHECK_DIALOG_SIZE(RationsDlgInfo, 228);
#endif

    switch (iMsg) {
    case WM_INITDIALOG:
#include "trvinit.inl"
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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "trvpaint.inl"

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
#if __BORLANDC__ == 0x410
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
#else
        int id;
        id = GetWindowWord(LOWORD(lParam), GWW_ID);
#endif
        if (id == kFillingLabel ||
            id == kMeagerLabel ||
            id == kBareLabel)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return (BOOL)Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "trvdraw.inl"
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

#include "trail/pace.inl"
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
typedef char TalkDlgSize[sizeof(TalkDlgInfo) == 228 ? 1 : -1];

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
#include "trvinit.inl"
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
        dlgInfo->figure.LoadDIB(Main::hSuppInst, Route::landmark->GetTalkerBmpID((short)lParam), 0, 0, 0, 0);
        dlgInfo->which = lParam;
        LoadString(Main::hSuppInst, Route::landmark->GetTalkerNameID((short)lParam),
                   text, sizeof text);
        SetWindowText(hDlg, text);
        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, Route::landmark->GetTalkerTextID((short)lParam),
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

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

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
#include "trvdraw.inl"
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
                           Route::landmark->GetTalkerWaveID((short)dlgInfo->which),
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
