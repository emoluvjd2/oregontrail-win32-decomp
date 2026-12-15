#ifndef OTWIN_GROUPED
#include "trvhelp.h"
#endif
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
#ifndef OTWIN_GROUPED
    CHECK_DIALOG_SIZE(RiverMethodExpDlgInfo, 56);
#endif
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
        SelectObject(wParam, Main::hSmallFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "trvdraw.inl"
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
