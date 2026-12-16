// STRTDATE.CPP. Choose the month of departure.
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../audio/playback.h"
#include "../app/oregon.h"
#include "../app/application_messages.h"
#include "../app/dialog_audio_controls.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "strtdate.h"

void MapDlgControl(HWND hParent, int childID, int dlgXUnit, int dlgYUnit);
void ResizeControl(HWND hDlg, int childID, int width, int height);
int SelectDialogCursor(int busy, HWND hDlg);

// STRTDATE.CPP (Win16 15:0000).
BOOL CALLBACK StartDateDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    StartDateDlgInfo* dlgInfo;
    HDC hDC;

    switch (iMsg) {
    case WM_DESTROY:
        dlgInfo = (StartDateDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        if (Main::cdROMversion) {
            CloseMCI();
        }
        return FALSE;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        dlgInfo = (StartDateDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return FALSE;
    }
    case WM_ERASEBKGND:
        return TRUE;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (StartDateDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            case kPlay:
                dlgInfo->playUp.Display(dis->hDC);
                break;
            case kStop:
                dlgInfo->stopUp.Display(dis->hDC);
                break;
            case kMarch:
                dlgInfo->marchUp.Display(dis->hDC);
                break;
            case kApril:
                dlgInfo->aprilUp.Display(dis->hDC);
                break;
            case kMay:
                dlgInfo->mayUp.Display(dis->hDC);
                break;
            case kJune:
                dlgInfo->juneUp.Display(dis->hDC);
                break;
            case kJuly:
                dlgInfo->julyUp.Display(dis->hDC);
                break;
            case kAugust:
                dlgInfo->augustUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                case kPlay:
                    dlgInfo->playDown.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopDown.Display(dis->hDC);
                    break;
                case kMarch:
                    dlgInfo->marchDown.Display(dis->hDC);
                    break;
                case kApril:
                    dlgInfo->aprilDown.Display(dis->hDC);
                    break;
                case kMay:
                    dlgInfo->mayDown.Display(dis->hDC);
                    break;
                case kJune:
                    dlgInfo->juneDown.Display(dis->hDC);
                    break;
                case kJuly:
                    dlgInfo->julyDown.Display(dis->hDC);
                    break;
                case kAugust:
                    dlgInfo->augustDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                case kPlay:
                    dlgInfo->playUp.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopUp.Display(dis->hDC);
                    break;
                case kMarch:
                    dlgInfo->marchUp.Display(dis->hDC);
                    break;
                case kApril:
                    dlgInfo->aprilUp.Display(dis->hDC);
                    break;
                case kMay:
                    dlgInfo->mayUp.Display(dis->hDC);
                    break;
                case kJune:
                    dlgInfo->juneUp.Display(dis->hDC);
                    break;
                case kJuly:
                    dlgInfo->julyUp.Display(dis->hDC);
                    break;
                case kAugust:
                    dlgInfo->augustUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitStartDateDlg(hDlg);
        HideCaret(0);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_CANCEL:
            PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        case kPlay:
            if (Main::soundOn) {
                OpenMCI(hDlg, "leaving.wav");
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::soundOn) {
                CloseMCI();
            }
            break;
        case kMarch:
        case kApril:
        case kMay:
        case kJune:
        case kJuly:
        case kAugust:
            // CSimTime counts months from January = 0.
            CUserGame::usergame->InitMonth((short)(wParam - kMarch + 2));
            PostMessageA(GetParent(hDlg), OTM_SHOW_STORE, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        }
        return TRUE;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        SetTextColor(hDC, 0);
        SetBkMode(hDC, TRANSPARENT);
        return (BOOL)Main::hBackBrush;

    case OTM_PAUSE_AUDIO:
        if (Main::cdROMversion && Main::soundOn) {
            StopMCI();
        }
        return TRUE;

    case OTM_SOUND_OFF:
        if (Main::cdROMversion) {
            CloseMCI();
        }
        return FALSE;
    }
    return FALSE;
}

// Fit the departure panel inside the parent window. Save the button
// images in DWL_USER and size each control to its released image.
void InitStartDateDlg(HWND hDlg)
{
    RECT parentRect;
    POINT pt;
    unsigned int dlgXUnit;
    unsigned int dlgYUnit;
    StartDateDlgInfo* dlgInfo;

    SendMessageA(hDlg, WM_SETFONT, (WPARAM)Main::hFont, TRUE);
    GetClientRect(GetParent(hDlg), &parentRect);
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y, parentRect.right - parentRect.left - 20,
                 parentRect.bottom - parentRect.top - 20, SWP_NOZORDER);

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    // Map the five template controls and the six departure choices
    // before adjusting the buttons to their artwork.
    MapDlgControl(hDlg, 0x057a, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x057b, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x057c, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x057d, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x057e, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kMarch, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kApril, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kMay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kJune, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kJuly, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kAugust, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);

    dlgInfo = new StartDateDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "StartDateDlgProc", MB_OK);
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

    // The resource DLL supplies both states of each month button.
    // The common Cancel button comes from the executable.
    dlgInfo->marchUp.LoadRes(Main::hSuppInst, kMarchUp);
    dlgInfo->marchDown.LoadRes(Main::hSuppInst, kMarchDown);
    dlgInfo->aprilUp.LoadRes(Main::hSuppInst, kAprilUp);
    dlgInfo->aprilDown.LoadRes(Main::hSuppInst, kAprilDown);
    dlgInfo->mayUp.LoadRes(Main::hSuppInst, kMayUp);
    dlgInfo->mayDown.LoadRes(Main::hSuppInst, kMayDown);
    dlgInfo->juneUp.LoadRes(Main::hSuppInst, kJuneUp);
    dlgInfo->juneDown.LoadRes(Main::hSuppInst, kJuneDown);
    dlgInfo->julyUp.LoadRes(Main::hSuppInst, kJulyUp);
    dlgInfo->julyDown.LoadRes(Main::hSuppInst, kJulyDown);
    dlgInfo->augustUp.LoadRes(Main::hSuppInst, kAugustUp);
    dlgInfo->augustDown.LoadRes(Main::hSuppInst, kAugustDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x0579);
    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);

    ResizeControl(hDlg, kMarch, dlgInfo->marchUp.width, dlgInfo->marchUp.height);
    ResizeControl(hDlg, kApril, dlgInfo->aprilUp.width, dlgInfo->aprilUp.height);
    ResizeControl(hDlg, kMay, dlgInfo->mayUp.width, dlgInfo->mayUp.height);
    ResizeControl(hDlg, kJune, dlgInfo->juneUp.width, dlgInfo->juneUp.height);
    ResizeControl(hDlg, kJuly, dlgInfo->julyUp.width, dlgInfo->julyUp.height);
    ResizeControl(hDlg, kAugust, dlgInfo->augustUp.width, dlgInfo->augustUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
}
