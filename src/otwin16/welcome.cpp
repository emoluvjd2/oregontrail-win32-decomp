// WELCOME.CPP. Start a journey or return to the title.
#include "otctrl.h"
#include "welcome.h"
#include "oregon.h"

// WELCOME.H also declares WelcomeWindow. The game opens the modeless
// dialog below, so its state lives in DWL_USER instead of an instance
// of that window class. WM_INITDIALOG sets it up and WM_DESTROY frees it.
//
// WM_DRAWITEM paints the raised or pressed bitmap for one button.
// WM_PAINT draws the background separately with the game palette.
//
// Only the CD edition loads the Play and Stop images.

struct WelcomeDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};

typedef char WelcomeDlgInfoSizeCheck[sizeof(WelcomeDlgInfo) == 252 ? 1 : -1];

void InitWelcomeDlg(HWND hDlg);

// The parent handles navigation after this window posts a choice.
// This lets the dialog destroy itself before the next screen opens.
// OK leads to party selection. Cancel returns to the title screen.
// Playback notifications are delivered here while the window is open.
int far pascal WelcomeDlgProc(HWND hDlg,
                             unsigned short iMsg,
                             unsigned short wParam,
                             long lParam)
{
    WelcomeDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Let the main message loop route keyboard input to this dialog.
        // InitWelcomeDlg gives the focus to OK, so leave it there.
        Main::hNonModalDlg = hDlg;
        InitWelcomeDlg(hDlg);
        return FALSE;

    case MM_MCINOTIFY:
    case OTM_SOUND_OFF:
        if (Main::cdROMversion)
            CloseMCI();
        return TRUE;

    case WM_DESTROY:
        Main::working = 1;
        dlgInfo = (WelcomeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (Main::cdROMversion)
            CloseMCI();
        break;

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
        // WM_PAINT covers the client area with the background bitmap.
        return TRUE;

    case WM_PAINT:
        HDC hDC;
        RECT updateRect;
        PAINTSTRUCT ps;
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
        return TRUE;

    case WM_CTLCOLOR:
        // Let the labels show the painted background through the text.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SelectObject(wParam, Main::hFont);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        return Main::hBackBrush;

    case WM_DRAWITEM:
#if __BORLANDC__ == 0x410
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
#else
        // BC5 rejects a later case label that bypasses initialization.
        DRAWITEMSTRUCT *dis;
        dis = (LPDRAWITEMSTRUCT)lParam;
#endif
        dlgInfo = (WelcomeDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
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
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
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
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // The button was released. Restore the raised image.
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
        case kPlay:
            // Play only on request. WM_DESTROY closes an unfinished clip.
            if (Main::soundOn) {
                OpenMCI(hDlg, "welcome.wav");
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::soundOn)
                CloseMCI();
            break;
        case BTN_CANCEL:
            PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        case BTN_OK:
            PostMessage(GetParent(hDlg), OTM_CHOOSE_PARTY, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        }
        return TRUE;

    case OTM_PAUSE_AUDIO:
        if (Main::cdROMversion && Main::soundOn)
            StopMCI();
        return TRUE;
    }
    return FALSE;
}

#if __BORLANDC__ >= 0x500
// Keep separate pointer loads on both allocation paths.
#pragma option -Od
#endif
// Fit the dialog to the parent, then load the images used by WM_DRAWITEM.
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

    // Inset the dialog by ten pixels on every side. Keep these offsets
    // in pixels. Only the child controls use dialog base units.

    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // Map the five numbered controls before the four buttons.
    MapDlgControl(hDlg, 0x4b3, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b4, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b5, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b6, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x4b7, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

    // The dialog owns its images until WM_DESTROY.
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
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x4b1);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}
