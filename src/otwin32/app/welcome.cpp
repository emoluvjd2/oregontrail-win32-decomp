// WELCOME.CPP. Offer party setup or a return to the title screen.

#include "../audio/playback.h"
#include "main.h"
#include <windows.h>
#include <mmsystem.h>
#include "welcome.h"
#include "gendlg.h"
#include "application_messages.h"
#include "../graphics/dialog_bitmap_ids.h"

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

// Make OK the default and size the buttons from their released images.
// Only the CD edition loads the Play and Stop button images.
void InitWelcomeDlg(HWND hDlg)
{
    enum {
        kWelcomeBackground = 1201,
        kWelcomeHeading = 1203,
        kWelcomeIntro, kWelcomeJourney, kWelcomeParty,
        kGoodLuck
    };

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

    // Dialog 212 places five blocks of text above the four buttons.
    MapDlgControl(hDlg, kWelcomeHeading, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kWelcomeIntro, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kWelcomeJourney, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kWelcomeParty, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kGoodLuck, dlgXUnit, dlgYUnit);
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
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, kWelcomeBackground);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}
