// Collect the leader, companions and occupation before choosing a date.

#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>


#include "usergame.h"
#include "constants.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"

// The player can leave gaps between names on the form. The saved
// party keeps the leader at index zero and packs the other names
// into consecutive slots. Empty slots at the end are marked dead
// so they do not consume food or take part in random events.
//
// A missing leader leaves the dialog open. Once a leader is present,
// the main window receives OTM_CHOOSE_START_DATE. Cancel returns
// to the title screen instead.

// The explanation window has its own controls. Keep its bitmaps
// separate so closing it leaves the party form ready to repaint.

struct WhoAmIDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};
// WhoAmIDlgInfo occupies 196 bytes in the Win16 build.
void GetWhoAmIInfo(HWND hDlg);
void InitWhoAmIDlg(HWND hDlg);
void PaintWhoAmIDlg(HWND hDlg);
struct WhoAmIExDlgInfo {
    DIBObj okUp, okDown;
};
// WhoAmIExDlgInfo occupies 56 bytes in the Win16 build.
int far pascal WhoAmIExplainDlgProc(HWND, unsigned short, unsigned short, long);
enum {
    kInfo = 0x131, kMenuClose = 0x466,
    kFirstOccupation = 0x51f, kLastOccupation = 0x526,
    kLeaderName = 0x528, kPartyName2, kPartyName3, kPartyName4, kPartyName5
};
// Collect the party names and the leader's occupation.
int far pascal WhoAmIDlgProc(HWND hDlg,
                           unsigned short iMsg,
                           unsigned short wParam, long lParam)
{
    static DLGPROC dlgProc;
    WhoAmIDlgInfo *dlgInfo;
    HWND hFocus;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Let the application route keys to the modeless dialog.
        Main::hNonModalDlg = hDlg;
        InitWhoAmIDlg(hDlg);
        return 0;

    case WM_DESTROY:
        dlgInfo = (WhoAmIDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (IsWindow(Main::hNonModalChild1))
            DestroyWindow(Main::hNonModalChild1);
        if (dlgProc)
            FreeProcInstance(dlgProc);
        Main::hNonModalDlg = 0;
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
        // The bitmap already covers the client area.
        return TRUE;

    case WM_CTLCOLOR:
        // Only the editable name fields need an opaque background.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) != CTLCOLOR_EDIT) {
            SelectObject(wParam, Main::hFont);
            SetBkMode(wParam, TRANSPARENT);
            return Main::hBackBrush;
        } else {
            return Main::hEditBrush;
        }

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        PaintWhoAmIDlg(hDlg);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return 0;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (WhoAmIDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kInfo:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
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
                case kInfo:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image when the button is released.
                switch (wParam) {
                case kInfo:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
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

    case WM_COMMAND:
        switch (wParam) {
        case kInfo:
            dlgProc = MakeProcInstance(
                (FARPROC)WhoAmIExplainDlgProc,
                Main::hInstance);
            CreateDialog(Main::hInstance, MAKEINTRESOURCE(223),
                         hDlg, dlgProc);
            return TRUE;
        case BTN_OK:
            // A leader is required even if all four other names are blank.
            GetWhoAmIInfo(hDlg);
            if (strlen(usergame->GetName(0)) == 0) {
                OTMessageBox(hDlg,
                             OT_TEXT_LEADER_NAME,
                             "Wagon Leader Name", MB_OK);
                SetFocus(GetDlgItem(hDlg, kLeaderName));
            } else {
                PostMessage(GetParent(hDlg), OTM_CHOOSE_START_DATE, 0, 0);
                DestroyWindow(hDlg);
            }
            return TRUE;

        case BTN_CANCEL:
            PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            DestroyWindow(hDlg);
            return TRUE;

        default:
            if (wParam < kLeaderName || wParam > kPartyName5) {
                hFocus = GetFocus();
                // Keep the current field when a party member is being edited.
                if (hFocus != GetDlgItem(hDlg, kPartyName2) &&
                    hFocus != GetDlgItem(hDlg, kPartyName3) &&
                    hFocus != GetDlgItem(hDlg, kPartyName4) &&
                    hFocus != GetDlgItem(hDlg, kPartyName5))
                    SetFocus(GetDlgItem(hDlg, kLeaderName));
            }
            return TRUE;
        }

    case kMenuClose:
    case OTM_RESTART_TIMER:
        hFocus = GetFocus();

        if (hFocus != GetDlgItem(hDlg, kPartyName2) &&
            hFocus != GetDlgItem(hDlg, kPartyName3) &&
            hFocus != GetDlgItem(hDlg, kPartyName4) &&
            hFocus != GetDlgItem(hDlg, kPartyName5))
            SetFocus(GetDlgItem(hDlg, kLeaderName));
        return TRUE;
    }

    return FALSE;
}

// A party member's position is determined by the order of the nonempty
// name fields. The leader always occupies slot zero. Read the remaining
// fields in order and skip any that contain only spaces.
//
// Empty slots at the end are marked dead so travel updates ignore them.
//
// The occupation is the zero-based index of the selected radio button.
void GetWhoAmIInfo(HWND hDlg)
{
    int i, j;
    signed char name[namelength];
    signed char *namePtr;

    // The leader uses a stricter check than the other party members.
    GetWindowText(GetDlgItem(hDlg, kLeaderName), name, namelength);
    namePtr = name;
    while (*namePtr == ' ') namePtr = namePtr + 1;
    if (strcmp(namePtr, "A") < 0) {
        // Preserve the original bytewise comparison with uppercase A.
        strcpy(name, "");
        SetWindowText(GetDlgItem(hDlg, kLeaderName), name);
    }
    usergame->SetName(0, namePtr);
    for (j = i = 1; i < peoplemax; ++i) {
        GetWindowText(GetDlgItem(hDlg, kLeaderName + i),
                      name, namelength);
        namePtr = name;
        while (*namePtr == ' ') namePtr = namePtr + 1;
        if (strlen(namePtr) > 0) {
            usergame->SetName(j, namePtr);
            ++j;
        }
    }
    while (j < peoplemax) {
        usergame->SetName(j, "");
        usergame->SetHealthCondition(j, dead);
        ++j;
    }

    // Only the selected occupation supplies the party's starting funds.
    for (i = 0; i < 8; ++i)
        if (SendMessage(GetDlgItem(hDlg, kFirstOccupation + i), BM_GETCHECK, 0, 0))
            usergame->InitOccupation(i);
}

// Size the dialog to fit inside the main window. Set up the eight
// occupation choices and the name fields, then load the images used
// by the three owner-drawn buttons.
//
// The leader starts with an empty field. The other names come from
// the saved party record. Keyboard input starts in the field for
// the leader.
void InitWhoAmIDlg(HWND hDlg)
{
    int dlgXUnit, dlgYUnit;
    int i;
    signed char text[100];
    RECT parentRect;
    POINT pt;
    WhoAmIDlgInfo *dlgInfo;

    // Convert the font metrics to dialog units for the controls.
    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Leave ten pixels between each edge of the dialog and the
    // parent window. Changes to the system font affect only the
    // spacing of the controls inside that border.
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // Lay out the labels, occupations, names and buttons in that order.
    for (i = 0x514; i <= 0x517; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    for (i = 0; i < 8; ++i)
        MapDlgControl(hDlg, i + kFirstOccupation, dlgXUnit, dlgYUnit);
    for (i = 0; i < peoplemax; ++i)
        MapDlgControl(hDlg, i + kLeaderName, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kInfo, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

    // The occupation names occupy consecutive string resources.
    for (i = 0; i < 8; ++i) {
        memset(text, 0, sizeof(text));
        LoadString(Main::hInstance, i + 160, text, sizeof(text));
        SetWindowText(GetDlgItem(hDlg, i + kFirstOccupation), text);
    }

    // The first occupation is initially selected.
    SendMessage(GetDlgItem(hDlg, kFirstOccupation), BM_SETCHECK, 1, 0);

    // Fill only the four optional fields.
    for (i = 1; i < peoplemax; ++i) {
        SetWindowText(GetDlgItem(hDlg, i + kLeaderName),
                      usergame->GetName(i));
    }
    for (i = 0; i < peoplemax; ++i) {
        PostMessage(GetDlgItem(hDlg, i + kLeaderName), EM_LIMITTEXT, namelength - 1, 0);
    }

    dlgInfo = new WhoAmIDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->explainUp.LoadRes(Main::hInstance, 0x2808);
    dlgInfo->explainDown.LoadRes(Main::hInstance, 0x2809);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hInstance, 0x519);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    SetFocus(GetDlgItem(hDlg, kLeaderName));
}

// The occupation box spans the first through last radio buttons.
// The Explain button determines its right edge. Use text metrics
// for the margins so they follow the current font.
//
// Restore the old pen before releasing the new one.
void PaintWhoAmIDlg(HWND hDlg)
{
    HDC hDC;
    HPEN hPen, hOldPen;
    RECT rect, boxRect;
    POINT pt;
    PAINTSTRUCT ps;
    TEXTMETRIC tm;
    WhoAmIDlgInfo *dlgInfo;

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);

    dlgInfo = (WhoAmIDlgInfo *)GetWindowLong(hDlg, DWL_USER);
    dlgInfo->backDIB.Display(hDC);

    // Window rectangles are in screen coordinates.
    GetClientRect(hDlg, &rect);
    GetTextMetrics(hDC, &tm);
    GetWindowRect(GetDlgItem(hDlg, kFirstOccupation), &rect);
    pt.x = rect.left; pt.y = rect.top;
    ScreenToClient(hDlg, &pt);
    boxRect.left = pt.x - tm.tmMaxCharWidth / 2;
    boxRect.top = pt.y - tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kLastOccupation), &rect);
    pt.y = rect.bottom;
    ScreenToClient(hDlg, &pt);
    boxRect.bottom = pt.y + tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kInfo), &rect);
    pt.x = rect.right + tm.tmMaxCharWidth / 2;
    ScreenToClient(hDlg, &pt);
    boxRect.right = pt.x;
    hPen = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
    hOldPen = (HPEN)SelectObject(hDC, hPen);
    SelectObject(hDC, Main::hBackBrush);
    Rectangle(hDC, boxRect.left, boxRect.top, boxRect.right, boxRect.bottom);

    SelectObject(hDC, hOldPen);
    DeleteObject(hPen);

    // Avoid taking focus away from another application.
    if (IsChild(hDlg, GetActiveWindow()) || GetActiveWindow() == hDlg) {
        SetFocus(GetDlgItem(hDlg, kLeaderName));
    }
    EndPaint(hDlg, &ps);
}

// Show a separate modeless window with the occupation comparison.
// Each row displays the cash available to a leader in that occupation.
// The first amount supplies the currency symbol for the column.
//
// The main message loop routes keyboard input to this window through
// hNonModalChild1. Closing it returns focus to the party dialog.
int far pascal WhoAmIExplainDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    signed char text[20];
    RECT dlgRect, parentRect;
    POINT centerPt;
    WhoAmIExDlgInfo *dlgInfo;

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
        // The dialog resource groups controls by column.
        for (i = 0x0546; i <= 0x054a; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        for (i = 0x0550; i <= 0x0557; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        for (i = 0x055a; i <= 0x0561; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        for (i = 0x0564; i <= 0x056b; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        for (i = 0x056e; i <= 0x0575; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        memset(text, 0, sizeof(text));
        text[0] = '$';
        itoa(1600, text + 1, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055a), text);

        memset(text, 0, sizeof(text));
        itoa(1200, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055b), text);

        memset(text, 0, sizeof(text));
        itoa(1200, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055c), text);

        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055d), text);

        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055e), text);

        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x055f), text);

        memset(text, 0, sizeof(text));
        itoa(400, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x0560), text);

        memset(text, 0, sizeof(text));
        itoa(400, text, 10);
        SetWindowText(GetDlgItem(hDlg, 0x0561), text);

        // Only the OK button needs pressed and raised images.
        dlgInfo = new WhoAmIExDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "WhoAmIDlgProc", MB_OK);
            PostQuitMessage(0);
            return 0;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (WhoAmIExDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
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
        // WM_PAINT fills the background with the dialog brush.
        return TRUE;

    case WM_CTLCOLOR:
        // The headings and OK button use the larger font.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (HIWORD(lParam) == CTLCOLOR_BTN ||
            id == 0x547 ||
            id == 0x548 ||
            id == 0x549 ||
            id == 0x54a)
            SelectObject(wParam, Main::hFont);
        else
            SelectObject(wParam, Main::hSmallFont);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        return Main::hBackBrush;

    case WM_PAINT:
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        HDC hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        GetClientRect(hDlg, &dlgRect);
        FillRect(hDC, &dlgRect, Main::hBackBrush);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (WhoAmIExDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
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
                // Selection cleared, so restore the raised image.
                if (wParam == BTN_OK)
                    dlgInfo->okUp.Display(dis->hDC);
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            DestroyWindow(hDlg);
            Main::hNonModalChild1 = 0;
        }
        return TRUE;
    }
    return FALSE;
}
