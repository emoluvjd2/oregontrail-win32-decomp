// Party setup, name editing and occupation information.
#include "main.h"
#include <windows.h>
#include <string.h>
#include "whoami.h"
#include "gendlg.h"
#include "application_messages.h"

#include "../trail/usergame.h"

static char kLeaderNameRequired[] =
    OT_TEXT_LEADER_NAME;
static char kLeaderNameCaption[] = "Wagon Leader Name";

enum {
    kMenuClose = 0x466,
    kAppActive = 0x467
};

// WHOAMI.CPP (Win16 14:0000).
// Read the party on OK. Keep the dialog open and focus the leader field
// if its name is empty. Otherwise advance to the departure date.
BOOL CALLBACK WhoAmIDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    static DLGPROC dlgProc;
    WhoAmIDlgInfo* dlgInfo;
    HWND hFocus;
    HDC hDC;

    switch (iMsg) {
    case WM_DESTROY:
        dlgInfo = (WhoAmIDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo) {
            delete dlgInfo;
        }
        // The occupation explanation can still be open when the player
        // accepts the party or returns to the title.
        if (IsWindow(Main::hNonModalChild1)) {
            DestroyWindow(Main::hNonModalChild1);
        }
        Main::hNonModalDlg = 0;
        return 1;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        PaintWhoAmIDlg(hDlg);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (WhoAmIDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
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
            case kInfo:
                dlgInfo->explainUp.Display(dis->hDC);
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
                case kInfo:
                    dlgInfo->explainDown.Display(dis->hDC);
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
                case kInfo:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG:
        Main::hNonModalDlg = hDlg;
        InitWhoAmIDlg(hDlg);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            // Copy all five fields before checking slot zero. Only the leader
            // needs a name to proceed to the departure date.
            GetWhoAmIInfo(hDlg);
            if (strlen(CUserGame::usergame->name[0]) == 0) {
                OTMessageBox(
                    hDlg, kLeaderNameRequired, kLeaderNameCaption, 0);
                SetFocus(GetDlgItem(hDlg, kLeaderName));
            } else {
                PostMessageA(GetParent(hDlg), OTM_CHOOSE_START_DATE, 0, 0);
                DestroyWindow(hDlg);
            }
            break;
        case BTN_CANCEL:
            PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            DestroyWindow(hDlg);
            break;
        case kInfo:
            dlgProc = (DLGPROC)WhoAmIExplainDlgProc;
            CreateDialogParamA(Main::hInstance, MAKEINTRESOURCE(kExplainDialog), hDlg, dlgProc, 0);
            break;
        default:
            // Name edits also send command notifications. Let the player type
            // in any of those fields without moving the insertion point.
            if (LOWORD(wParam) < kLeaderName || LOWORD(wParam) > kPartyName5) {
                hFocus = GetFocus();
                if (hFocus != GetDlgItem(hDlg, kPartyName2) &&
                    hFocus != GetDlgItem(hDlg, kPartyName3) &&
                    hFocus != GetDlgItem(hDlg, kPartyName4) &&
                    hFocus != GetDlgItem(hDlg, kPartyName5)) {
                    SetFocus(GetDlgItem(hDlg, kLeaderName));
                }
            }
            break;
        }
        return 1;
    case WM_CTLCOLOREDIT:
        return (LONG)Main::hEditBrush;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        SetTextColor(hDC, 0);
        SetBkMode(hDC, TRANSPARENT);
        return (LONG)Main::hBackBrush;
    case kMenuClose:
    case kAppActive:
        // When the menu closes or the game regains focus, keep the active
        // companion field. Use the leader field as the default.
        hFocus = GetFocus();
        if (hFocus != GetDlgItem(hDlg, kPartyName2) &&
            hFocus != GetDlgItem(hDlg, kPartyName3) &&
            hFocus != GetDlgItem(hDlg, kPartyName4) &&
            hFocus != GetDlgItem(hDlg, kPartyName5)) {
            SetFocus(GetDlgItem(hDlg, kLeaderName));
        }
        return 1;
    }
    return 0;
}
