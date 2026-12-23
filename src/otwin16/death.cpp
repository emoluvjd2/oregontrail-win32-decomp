// Show the end of the journey and offer to record an epitaph.

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>


#include "constant.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "graves.h"

// The death scene and the inscription editor use separate dialogs.
// The editor appends the wagon leader's name to the prompt, then
// accepts a separate inscription. Only the inscription goes into
// the text passed to SaveGrave.
//
// The edit control can return more than one line. Each carriage
// return and line feed becomes a space before the grave is saved.
// Cancel leaves the existing grave record alone.

// The death scene keeps a pair of bitmaps for each button.
struct DeathDlgInfo {
    DIBObj yesUp, yesDown;
    DIBObj noUp, noDown;
    DIBObj okUp, okDown;
    DIBObj deathImage;
};
// DeathDlgInfo occupies 196 bytes in the Win16 build.

enum { kEpitaphDlg = 222, kEpitaphPrompt = 18000 };
// The epitaph editor has its own OK and Cancel buttons.
struct EpitaphDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
};
// EpitaphDlgInfo occupies 112 bytes in the Win16 build.

// The grave survives the dialog. SaveGrave uses
// the current position on the trail to decide where the next party
// can find the inscription.

#include "midi.h"
// Offer the player a chance to leave an epitaph before returning to the title.
int far pascal DeathDlgProc(HWND hDlg, unsigned short iMsg,
                           unsigned short wParam, long lParam)
{
    // The dialog owns the button bitmaps and the scene until WM_DESTROY.
    DeathDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        int dlgXUnit, dlgYUnit;
        RECT parentRect;
        POINT pt;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;

        // Leave ten pixels of the parent visible around the dialog.
        GetClientRect(GetParent(hDlg), &parentRect);
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        pt.x = parentRect.left + 10;
        pt.y = parentRect.top + 10;
        SetWindowPos(hDlg, 0, pt.x, pt.y,
                     Width(parentRect) - 20,
                     Height(parentRect) - 20,
                     SWP_NOZORDER);

        MapDlgControl(hDlg, 18002, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, 18003, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kEpitaphPrompt, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // State 7 is travel_state. A party lost while rafting gets only OK.
        if (LOWORD(lParam) != 7 ||
            !Main::enableEpitaphs) {
            // Dismiss the dialog with OK when no inscription is possible.
            ShowWindow(GetDlgItem(hDlg, kEpitaphPrompt), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_SHOW);
            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        } else {
            // Yes opens the editor. No ends the journey immediately.
            ShowWindow(GetDlgItem(hDlg, kEpitaphPrompt), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_HIDE);
        }
        if (Main::musicOn) {
            if (Main::cdROMversion) {
                OpenMCI(hDlg, "deathsng.wav");
                PlayMCI();
            } else {
                OpenMidi(hDlg, "bury.mid");
                PlayMidi(0);
            }
        }

        dlgInfo = new DeathDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "DeathDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->yesUp.LoadRes(Main::hInstance, 0x284d);
        dlgInfo->yesDown.LoadRes(Main::hInstance, 0x284e);
        dlgInfo->noUp.LoadRes(Main::hInstance, 0x284f);
        dlgInfo->noDown.LoadRes(Main::hInstance, 0x2850);
        dlgInfo->okUp.LoadRes(Main::hInstance, 0x2851);
        dlgInfo->okDown.LoadRes(Main::hInstance, 0x2852);
        dlgInfo->deathImage.LoadRes(Main::hInstance, 18001);
        dlgInfo->deathImage.LoadDIB(Main::hInstance, 0x3cd6, 0, 0, 0, 0);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (DeathDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }

    case WM_ERASEBKGND:
        // WM_PAINT fills the whole client rectangle.
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SelectObject(wParam, Main::hFont);
        if (HIWORD(lParam) == CTLCOLOR_STATIC) {
            SetBkMode(wParam, TRANSPARENT);
            SetTextColor(wParam, 0x00ffffffL);
        }
        return GetStockObject(BLACK_BRUSH);

    case WM_PAINT:
        HDC hDC;
        RECT rect;
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgInfo = (DeathDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        GetClientRect(hDlg, &rect);
        FillRect(hDC, &rect, GetStockObject(BLACK_BRUSH));
        dlgInfo->deathImage.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (DeathDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_YES:
                dlgInfo->yesUp.Display(dis->hDC);
                break;
            case BTN_NO:
                dlgInfo->noUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_YES:
                    dlgInfo->yesDown.Display(dis->hDC);
                    break;
                case BTN_NO:
                    dlgInfo->noDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Releasing a pressed button restores its raised image.
                switch (wParam) {
                case BTN_YES:
                    dlgInfo->yesUp.Display(dis->hDC);
                    break;
                case BTN_NO:
                    dlgInfo->noUp.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        // All three choices eventually return to the title.
        switch (wParam) {
        case BTN_YES:
            DLGPROC dlgProc;
            if (Main::musicOn) {
                if (Main::cdROMversion)
                    CloseMCI();
                else
                    CloseMidi();
            }
            dlgProc = MakeProcInstance((FARPROC)EpitaphDlgProc,
                                       Main::hInstance);
            DialogBox(Main::hInstance, MAKEINTRESOURCE(kEpitaphDlg),
                      hDlg, dlgProc);
            FreeProcInstance(dlgProc);
        // Fall through to close the journey after the epitaph dialog.
        case BTN_NO:
        case BTN_OK:
            PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            EndDialog(hDlg, 0);
            break;
        }
        return TRUE;

    case OTM_PAUSE_AUDIO:
        if (Main::musicOn) {
            if (Main::cdROMversion)
                StopMCI();
            else
                StopMidi();
        }
    }
    return FALSE;
}


enum { kEpitaphLabel = 18010, kLeader = 18011, kInscription = 18013 };

// Start with the leader's name. Only OK saves the inscription
// in the grave record for other parties to find along the trail.
int far pascal EpitaphDlgProc(HWND hDlg, unsigned short iMsg,
                             unsigned short wParam, long lParam)
{
    EpitaphDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        int dlgXUnit, dlgYUnit;
        signed char text[maxepitaph + 1];
        RECT parentRect, dlgRect;
        POINT pt;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        // Map the dialog to the current font, then center it on the parent.
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetClientRect(GetParent(hDlg), &parentRect);
        GetWindowRect(hDlg, &dlgRect);
        pt.x = CenterX(parentRect);
        pt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &pt);
        SetWindowPos(hDlg, 0, pt.x - Width(dlgRect) / 2,
                     pt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        // Reserve enough room for the name after the existing prompt.
        memset(text, 0, maxepitaph);
        GetWindowText(GetDlgItem(hDlg, kLeader), text,
                      maxepitaph - strlen(usergame->GetName(0)) - 1);
        strcat(text, usergame->GetName(0));
        SetWindowText(GetDlgItem(hDlg, kLeader), text);
        memset(text, 0, maxepitaph);

        MapDlgControl(hDlg, kEpitaphLabel, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kLeader, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kInscription, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        PostMessage(GetDlgItem(hDlg, kInscription), EM_LIMITTEXT,
                    maxepitaph - 1, 0);
        PostMessage(GetDlgItem(hDlg, kInscription), WM_SETFONT, Main::hFont, 0);
        SetFocus(GetDlgItem(hDlg, kInscription));

        dlgInfo = new EpitaphDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "EpitaphDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, kInscription));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (EpitaphDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;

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
        // Let Windows erase before the dialog repaints.
        return FALSE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetTextColor(wParam, 0);
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        if (HIWORD(lParam) != CTLCOLOR_EDIT) {
            if (id == kLeader)
                SelectObject(wParam, Main::hFont);
            else
                SelectObject(wParam, Main::hSmallFont);
            SetBkMode(wParam, TRANSPARENT);
            return Main::hBackBrush;
        } else {
            SelectObject(wParam, Main::hFont);
            return FALSE;
        }

    case WM_PAINT:
        HDC hDC;
        RECT rect;
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        GetClientRect(hDlg, &rect);
        FillRect(hDC, &rect, Main::hBackBrush);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (EpitaphDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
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
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Redraw the raised button on release.
                switch (wParam) {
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
        signed char *textPtr;
        switch (wParam) {
        case BTN_OK:
            GetWindowText(GetDlgItem(hDlg, kInscription),
                          text, maxepitaph);
            // The INI file stores the inscription on a single line.
            textPtr = text;
            while (*textPtr) {
                if (*textPtr == '\n' || *textPtr == '\r')
                    *textPtr = ' ';
                textPtr++;
            }
            grave->SaveGrave(text);
            // Fall through to close the dialog.
        case BTN_CANCEL:
            EndDialog(hDlg, 0);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
