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
#ifndef OTWIN_GROUPED
    CHECK_DIALOG_SIZE(PaceDlgInfo, 228);
#endif

    switch (iMsg) {
    case WM_INITDIALOG:
#include "../trvinit.inl"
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

#include "../trvbase.inl"

    case WM_ERASEBKGND:
#include "../trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "../trvpaint.inl"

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
        if (id == kSteadyLabel ||
            id == kStrenuousLabel ||
            id == kGruelingLabel)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return (BOOL)Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "../trvdraw.inl"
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

