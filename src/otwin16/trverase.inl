        // Fill only the exposed part of the dialog.
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;
