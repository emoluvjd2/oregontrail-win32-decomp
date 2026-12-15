// WELCOME.CPP, WM_PAINT. The caller handles the dialog return value.
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgInfo = (WelcomeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        if (GetUpdateRect(hDlg, &updateRect, FALSE)) {
            hDC = BeginPaint(hDlg, &ps);
            SelectPalette(hDC, Main::hPal, 0);
            UnrealizeObject(Main::hPal);
            RealizePalette(hDC);
            dlgInfo->backDIB.Display(hDC);
            EndPaint(hDlg, &ps);
        }
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
