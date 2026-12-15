// INTRO.CPP. The three-page introduction uses the same controls in both editions.
struct IntroDlgInfo {
    DIBObj prevUp;
    DIBObj prevDown;
    DIBObj nextUp;
    DIBObj nextDown;
    DIBObj okUp;
    DIBObj okDown;
};

// The Guide Book has its own current_item.
static int current_item;

enum {
    kIntroPrevious = 0x137,
    kIntroNext = 0x138,
    kIntroText = 32000,
    kIntroFirstPage = 32001
};

LRESULT CALLBACK IntroDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    // Horizontal and vertical dialog base units convert the control
    // positions to pixels. VC4 assigns them differently in reverse order.
    int dlgYUnit, dlgXUnit;
    HDC hDC;
    RECT dlgRect, parentRect;
    POINT centerPt;
    PAINTSTRUCT ps;
    HGLOBAL hText;
    LPCSTR text;
    IntroDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x - Width(dlgRect) / 2,
            centerPt.y - Height(dlgRect) / 2,
            Width(dlgRect), Height(dlgRect),
            SWP_NOZORDER);

        MapDlgControl(hDlg, kIntroText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kIntroPrevious, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kIntroNext, dlgXUnit, dlgYUnit);

        // Each page is a separate RCDATA string. UnlockResource is a no-op on Win32.
        current_item = 0;
        ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_HIDE);
        hText = LoadResource(Main::hInstance,
            FindResource(Main::hInstance, (LPCSTR)(kIntroFirstPage), RT_RCDATA));
        text = (LPCSTR)LockResource(hText);
        SetWindowText(GetDlgItem(hDlg, kIntroText), text);
        UnlockResource(hText);
        FreeResource(hText);

        dlgInfo = new IntroDlgInfo;
        if (dlgInfo == 0) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "IntroDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }

        dlgInfo->prevUp.LoadRes(Main::hInstance, kPreviousUp);
        dlgInfo->prevDown.LoadRes(Main::hInstance, kPreviousDown);
        dlgInfo->nextUp.LoadRes(Main::hInstance, kNextUp);
        dlgInfo->nextDown.LoadRes(Main::hInstance, kNextDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        ResizeControl(hDlg, kIntroPrevious, dlgInfo->prevUp.width, dlgInfo->prevUp.height);
        ResizeControl(hDlg, kIntroNext, dlgInfo->nextUp.width, dlgInfo->nextUp.height);

        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;
    }

    case WM_DESTROY: {
        dlgInfo = (IntroDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;
    }

        // The drawing variables enter scope after setup and cleanup.
        RECT rect;
        DRAWITEMSTRUCT *dis;

    case WM_ERASEBKGND: {
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect((HDC)wParam, &rect, Main::hBackBrush);
        }
        return TRUE;
    }

    case WM_CTLCOLORDLG:
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        SelectObject((HDC)wParam, Main::hFont);
        return (long)Main::hBackBrush;

    case WM_CTLCOLORSTATIC:
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        SelectObject((HDC)wParam, Main::hSmallFont);
        return (long)Main::hBackBrush;
    case WM_PAINT: {
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }

    case WM_DRAWITEM: {
        dis = (DRAWITEMSTRUCT*)lParam;
        dlgInfo = (IntroDlgInfo*)GetWindowLong(hDlg, DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kIntroPrevious:
                dlgInfo->prevUp.Display(dis->hDC);
                break;
            case kIntroNext:
                dlgInfo->nextUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kIntroPrevious:
                    dlgInfo->prevDown.Display(dis->hDC);
                    break;
                case kIntroNext:
                    dlgInfo->nextDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kIntroPrevious:
                    dlgInfo->prevUp.Display(dis->hDC);
                    break;
                case kIntroNext:
                    dlgInfo->nextUp.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kIntroPrevious:
            Main::working = 1;
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            if (current_item > 0) {
                --current_item;
            }
            if (current_item <= 0) {
                ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_HIDE);
            }
            ShowWindow(GetDlgItem(hDlg, kIntroNext), SW_SHOW);
            hText = LoadResource(Main::hInstance,
                FindResource(Main::hInstance, (LPCSTR)(kIntroFirstPage + current_item), RT_RCDATA));
            text = (LPCSTR)LockResource(hText);
            SetWindowText(GetDlgItem(hDlg, kIntroText), text);
            UnlockResource(hText);
            FreeResource(hText);
            Main::working = 0;
            SetCursor(LoadCursor(NULL, IDC_ARROW));
            break;

        case kIntroNext:
            Main::working = 1;
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            if (current_item < 2) {
                ++current_item;
            }
            if (current_item >= 2) {
                ShowWindow(GetDlgItem(hDlg, kIntroNext), SW_HIDE);
            }
            ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_SHOW);
            hText = LoadResource(Main::hInstance,
                FindResource(Main::hInstance, (LPCSTR)(kIntroFirstPage + current_item), RT_RCDATA));
            text = (LPCSTR)LockResource(hText);
            SetWindowText(GetDlgItem(hDlg, kIntroText), text);
            UnlockResource(hText);
            FreeResource(hText);
            Main::working = 0;
            SetCursor(LoadCursor(NULL, IDC_ARROW));
            break;

        case BTN_OK:
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }

    return FALSE;
}
