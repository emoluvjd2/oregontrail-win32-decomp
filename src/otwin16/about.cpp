// Scroll the credits and animate the buffalo.

#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "animate.h"

// The buffalo has its own animation timer. The credits can advance
// without changing its position or restarting its current frame.

enum { kBuffaloBitmap = 2003, kBuffaloWidth = 58, kBuffaloHeight = 38,
       kBuffaloRight = 180, kBufferSize = 5000 };

// The credit and animation timers share this state between ticks.
static int which_credit;
static int played_bloop;
static AnimationObject *buffalo_guy;
static Image *back;
static HGLOBAL hoffscreen;
static signed char huge *offscreen;
static HGLOBAL hbuf;
static signed char huge *buf;

// The button images live in the dialog until WM_DESTROY.
struct AboutDlgInfo {
    DIBObj okUp, okDown;
};
// AboutDlgInfo occupies 56 bytes in the Win16 build.

enum { kCreditTimer = 30001, kAnimationTimer = 30005,
       kCreditText = 30000, kAboutText = 30002,
       kAboutResource = 30003, kCreditResource = 24000,
       kMenuClose = 0x466 };

int far pascal AboutDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    // Center the dialog on the client area of the parent window.
    int dlgXUnit, dlgYUnit;
    HDC hDC;
    RECT dlgRect, parentRect;
    POINT centerPt;
    PAINTSTRUCT ps;

    HGLOBAL hText;
    signed char *text;
    DIBObj *dib;
    AboutDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        if (Main::cdROMversion == 1) {
            if (wParam != MCI_NOTIFY_SUCCESSFUL) {
                CloseMCI();
            } else {
                if (!played_bloop) {
                    CloseMCI();
                    if (Main::soundOn) {
                        OpenMCI(hDlg, "blup.wav");
                        PlayMCI();
                    }
                    played_bloop = 1;
                } else {
                    CloseMCI();
                    if (Main::musicOn) {
                        OpenMCI(hDlg, "theme.wav");
                        PlayMCI();
                    }
                }
            }
        }
        return TRUE;

    case WM_INITDIALOG:
        Main::working = 1;
        buffalo_guy = new AnimationObject;
        back = new Image(Main::hSuppInst, 250, 60, 0);
        hoffscreen = GlobalAlloc(GMEM_FIXED, kBufferSize);
        offscreen = (signed char huge *)GlobalLock(hoffscreen);
        hbuf = LoadResource(Main::hSuppInst, FindResource(Main::hSuppInst,
                            MAKEINTRESOURCE(kBuffaloBitmap), RT_RCDATA));
        buf = (signed char huge *)LockResource(hbuf);
        back->x = 0;

        // The buffalo enters from the left along the bottom of the dialog.
        back->y = 190;
        buffalo_guy->SetCurrentFrame(0);
        buffalo_guy->SetBits(buf);
        buffalo_guy->SetDirection(0);
        buffalo_guy->SetTransparentColor(225);
        buffalo_guy->SetTotalFrames(9);
        buffalo_guy->width = kBuffaloWidth;
        buffalo_guy->height = kBuffaloHeight;
        buffalo_guy->x = -70;
        buffalo_guy->y = 0;
        buffalo_guy->InitFrameBits();

        played_bloop = 0;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2, Width(dlgRect),
                     Height(dlgRect), SWP_NOZORDER);

        MapDlgControl(hDlg, kCreditText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kAboutText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, 30006, dlgXUnit, dlgYUnit);

        // Keep the About text in place as the credits change.
        which_credit = 0;

        hText = LoadResource(Main::hSuppInst, FindResource(Main::hSuppInst,
                             MAKEINTRESOURCE(kAboutResource), RT_RCDATA));
        text = LockResource(hText);
        SetWindowText(GetDlgItem(hDlg, kAboutText), text);
        GlobalUnlock(hText);
        FreeResource(hText);

        hText = LoadResource(Main::hSuppInst, FindResource(Main::hSuppInst,
                             (LPCSTR)(kCreditResource + which_credit), RT_RCDATA));
        text = LockResource(hText);
        SetWindowText(GetDlgItem(hDlg, kCreditText), text);
        GlobalUnlock(hText);
        FreeResource(hText);

        if (Main::cdROMversion && Main::musicOn) {
            OpenMCI(hDlg, "theme.wav");
            PlayMCI();
        }
        SetTimer(hDlg, kCreditTimer, 7000, 0);
        SetTimer(hDlg, kAnimationTimer, 200, 0);

        dlgInfo = new AboutDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC,
                       "AboutDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (AboutDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;

    case OTM_PAUSE:
        if (Main::cdROMversion)
            CloseMCI();
        KillTimer(hDlg, kCreditTimer);
        KillTimer(hDlg, kAnimationTimer);
        return TRUE;

    case kMenuClose:
        if (Main::cdROMversion && Main::musicOn) {
            OpenMCI(hDlg, "theme.wav");
            PlayMCI();
        }
        SetTimer(hDlg, kCreditTimer, 7000, 0);
        SetTimer(hDlg, kAnimationTimer, 200, 0);
        return TRUE;

    case WM_TIMER:
        if (wParam == kAnimationTimer) {
            buffalo_guy->ClearOffscreen(*back, offscreen);
            memset(offscreen, clr_background, kBufferSize);
            buffalo_guy->CopyObject(*buffalo_guy, offscreen, *back);
            HDC dc = GetDC(hDlg);
            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            buffalo_guy->DrawAnimationObject(dc, *back, offscreen);
            ReleaseDC(hDlg, dc);

            buffalo_guy->x += 10;
            // Only the first four frames form the running cycle.
            int frame = buffalo_guy->GetCurrentFrame();
            if (frame < 4) {
                ++frame;
                if (frame > 3)
                    frame = 0;
                buffalo_guy->SetCurrentFrame(frame);
            }
            if (buffalo_guy->x > kBuffaloRight) {
                buffalo_guy->x = kBuffaloRight;
                if (!random(10)) {
                    buffalo_guy->SetCurrentFrame(8 - random(3));
                }
            }
        } else {
            ++which_credit;
            if (which_credit > 13)
                which_credit = 0;
            hText = LoadResource(Main::hSuppInst, FindResource(Main::hSuppInst,
                                 (LPCSTR)(kCreditResource + which_credit), RT_RCDATA));
            text = LockResource(hText);
            SetWindowText(GetDlgItem(hDlg, kCreditText), text);
            GlobalUnlock(hText);
            FreeResource(hText);
        }
        return TRUE;

    case WM_ERASEBKGND:
        {
            RECT rect;
            SelectPalette(wParam, Main::hPal, 0);
            RealizePalette(wParam);
            if (GetUpdateRect(hDlg, &rect, FALSE))
                FillRect(wParam, &rect, Main::hBackBrush);
        }
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) == CTLCOLOR_STATIC)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
        Main::working = 1;
        hDC = BeginPaint(hDlg, &ps);
        dib = new DIBObj;
        dib->LoadRes(Main::hSuppInst, 30000);
        dib->Display(hDC);
        delete dib;
        dib = new DIBObj;
        dib->LoadRes(Main::hSuppInst, 30001);
        dib->Display(hDC);
        delete dib;
        EndPaint(hDlg, &ps);
        Main::working = 0;
        return TRUE;

    case WM_DRAWITEM:
        {
            // The OK button uses the pressed image only while selected.
            DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
            dlgInfo = (AboutDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
                } else {
                    // Button release restores the unpressed image.
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okUp.Display(dis->hDC);
                        break;
                    }
                }
                break;
            }
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            GlobalUnlock(hoffscreen);
            GlobalFree(hoffscreen);
            GlobalUnlock(hbuf);
            FreeResource(hbuf);
            delete back;
            delete buffalo_guy;

            KillTimer(hDlg, kCreditTimer);
            KillTimer(hDlg, kAnimationTimer);
            if (Main::cdROMversion)
                CloseMCI();
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
