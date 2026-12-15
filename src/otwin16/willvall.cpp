// WILLVALL.CPP. Arrival in the Willamette Valley.
#include "otctrl.h"
#include "midi.h"

// The illustration and the raised panel have separate resources.
// The first describes a bitmap and where to draw it. The second
// gives the rectangle that WM_PAINT fills before drawing the bevel.
enum {
    kValleyBackground = 0x445c,
    kValleyPanel = 0x445d
};

// DWL_USER points to these three bitmap descriptors until WM_DESTROY.
// WM_DRAWITEM switches between the two button images as the player
// presses and releases OK. WM_PAINT draws the valley behind the controls.
struct WillVallDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj backDIB;
};
typedef char WillVallDlgSize[sizeof(WillVallDlgInfo) == 84 ? 1 : -1];

// The main window creates this modeless dialog when the party arrives.
// Play the CD recording or the MIDI version of the arrival music.
// The parent opens the score dialog after the player dismisses this one.
int far pascal WillVallDlgProc(HWND hDlg, unsigned short iMsg,
                               unsigned short wParam, long lParam)
{
    // Fetch the bitmap descriptors from the dialog on each paint request.
    WillVallDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        int dlgXUnit, dlgYUnit;
        RECT parentRect;
        POINT pt;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;

        // Leave a ten-pixel border inside the parent window.
        GetClientRect(GetParent(hDlg), &parentRect);
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        pt.x = parentRect.left + 10;
        pt.y = parentRect.top + 10;
        SetWindowPos(hDlg, 0, pt.x, pt.y,
                     Width(parentRect) - 20,
                     Height(parentRect) - 20,
                     SWP_NOZORDER);
        GetClientRect(hDlg, &parentRect);

        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        if (Main::musicOn) {
            if (Main::cdROMversion) {
                OpenMCI(hDlg, "land18.wav");
                PlayMCI();
            } else {
                OpenMidi(hDlg, "land18.mid");
                PlayMidi(0);
            }
        }

        dlgInfo = new WillVallDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "WillVallDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->backDIB.LoadRes(Main::hInstance, kValleyBackground);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (WillVallDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (Main::musicOn) {
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        }
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        }
        else if (GetClassWord(wParam, GCW_HCURSOR)) {
            SetCursor(GetClassWord(wParam, GCW_HCURSOR));
            return TRUE;
        } else {
            return FALSE;
        }

    case WM_ERASEBKGND:
        // Let WM_PAINT draw the background without a separate erase.
        return TRUE;

    case WM_CTLCOLOR:
        // Keep the panel visible through the text.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
#if __BORLANDC__ >= 0x500
    // BC5 rejects a later case label that skips the panel constructor.
    // BC3.1 uses the enclosing switch scope for the draw-item pointer.
    {
#endif
        RaisedPanel panel;
        HDC hDC;
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        dlgInfo = (WillVallDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC);
        panel.LoadRes(Main::hInstance, kValleyPanel);
        FillRect(hDC, &panel.rect, Main::hBackBrush);
        panel.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;
#if __BORLANDC__ >= 0x500
    }
#endif

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis; dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (WillVallDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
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
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            }
            else {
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
        // Queue the transition so this dialog closes before scoring starts.
        if (wParam == BTN_OK) {
            PostMessage(GetParent(hDlg), OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            DestroyWindow(hDlg);
        }
        return TRUE;

    case OTM_CLOSE_AUDIO:
        if (Main::cdROMversion)
            CloseMCI();
        else
            CloseMidi();
        return TRUE;

    case OTM_PAUSE_AUDIO:
        if (Main::cdROMversion)
            StopMCI();
        else
            StopMidi();
        return TRUE;
    }
    return FALSE;
}
