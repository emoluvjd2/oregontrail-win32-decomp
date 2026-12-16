#define WIN32_LEAN_AND_MEAN
// Welcome dialog for party setup.

#include "../audio/playback.h"
#include "main.h"
#include <windows.h>
#include <mmsystem.h>
#include "welcome.h"
#include "gendlg.h"
#include "application_messages.h"

// WELCOME.CPP (Win16 13:0000).
// Post the next screen to the parent before closing the welcome dialog.
// OK leads to party setup and Cancel returns to the title.
BOOL CALLBACK WelcomeDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    RECT updateRect;
    WelcomeDlgInfo* dlgInfo;
    HDC hDC;

    switch (iMsg) {
    case WM_DESTROY:
        Main::working = 1;
        dlgInfo = (WelcomeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        if (Main::cdROMversion != 0) {
            CloseMCI();
        }
        break;

    case WM_PAINT:
#include "welcome_paint.inl"
        return 1;

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (WelcomeDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        // Redraw a released button for a full repaint. A selection change
        // chooses the pressed or released picture as the mouse moves.
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            case kPlay:
                dlgInfo->playUp.Display(dis->hDC);
                break;
            case kStop:
                dlgInfo->stopUp.Display(dis->hDC);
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
                case kPlay:
                    dlgInfo->playDown.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopDown.Display(dis->hDC);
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
                case kPlay:
                    dlgInfo->playUp.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }
    case WM_INITDIALOG:
        Main::hNonModalDlg = hDlg;
        InitWelcomeDlg(hDlg);
        break;

    case WM_COMMAND:
        // The parent opens the next screen after this modeless dialog
        // has released its pictures and closed the welcome recording.
        switch (LOWORD(wParam)) {
        case BTN_OK:
            PostMessageA(GetParent(hDlg), OTM_CHOOSE_PARTY, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        case BTN_CANCEL:
            PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        case kPlay:
            if (Main::soundOn != 0) {
                OpenMCI(hDlg, "welcome.wav");
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::soundOn != 0) {
                CloseMCI();
            }
            break;
        }
        return 1;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        return (LONG)Main::hBackBrush;

    // The recording ends either on a playback notification or when
    // sound is disabled. In both cases the CD version closes the device.
    case MM_MCINOTIFY:
    case OTM_SOUND_OFF:
        if (Main::cdROMversion != 0) {
            CloseMCI();
        }
        return 1;

    case OTM_PAUSE_AUDIO:
        // A temporary pause stops playback but leaves the device open.
        if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            StopMCI();
        }
        return 1;
    }
    return 0;
}
