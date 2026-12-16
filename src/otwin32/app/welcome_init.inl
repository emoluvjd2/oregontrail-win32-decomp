// WELCOME.CPP, lines 209-267.
// Make OK the default and size the buttons from their released images.
// Only the CD edition loads the Play and Stop button images.
void InitWelcomeDlg(HWND hDlg)
{
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;
    WelcomeDlgInfo *dlgInfo;

    SendMessage(hDlg, WM_SETFONT, (WPARAM)Main::hFont, TRUE);
    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    // Leave a ten-pixel border on all four sides. The controls inside
    // the panel still use the dialog template units.
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y, parentRect.right - parentRect.left - 20,
                 parentRect.bottom - parentRect.top - 20, SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    MapDlgControl(hDlg, 0x4b3, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b4, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b5, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b6, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b7, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

    dlgInfo = new WelcomeDlgInfo;
    if (!dlgInfo) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "WelcomeDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    if (Main::cdROMversion) {
        dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
        dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
        dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
        dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
        ResizeControl(hDlg, kPlay, dlgInfo->playUp.width, dlgInfo->playUp.height);
        ResizeControl(hDlg, kStop, dlgInfo->stopUp.width, dlgInfo->stopUp.height);
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    // The background comes from the companion DLL. Button pictures
    // come from the executable and stay with the dialog until teardown.
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x4b1);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}
