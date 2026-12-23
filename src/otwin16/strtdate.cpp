// Set the departure month before the first visit to the store.

#include <string.h>
#include <stdlib.h>

#include <windows.h>
#include <mmsystem.h>


#include "usergame.h"
#include "constant.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"

// A month button starts two operations. InitMonth sets the calendar,
// then the main window receives OTM_SHOW_STORE. The dialog can go
// away before the store opens because the party owns the calendar.
//
// The control IDs and month numbers each form a consecutive range.
// Subtracting kMarch gives the number of months since March.
// Adding march converts that distance to a simulation month.
//
// The CD adds a spoken explanation. Play opens the recording and
// Stop closes it. A pause request from another window stops the
// current playback without selecting a departure date.
//
// Cancel closes the dialog and sends the player back to the title.

void InitStartDateDlg(HWND hDlg);

// Month button IDs advance in calendar order, starting in March.
enum { kMarch = 0x582, kApril, kMay, kJune, kJuly, kAugust };

// Each button has a normal image and a pressed image. Only the CD
// version loads the Play and Stop buttons.
struct StartDateDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj marchUp, marchDown;
    DIBObj aprilUp, aprilDown;
    DIBObj mayUp, mayDown;
    DIBObj juneUp, juneDown;
    DIBObj julyUp, julyDown;
    DIBObj augustUp, augustDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};
// The dialog stores nineteen bitmaps, including the background.

#define kMarchUp          0x283d
#define kMarchDown        0x283e
#define kAprilUp          0x283f
#define kAprilDown        0x2840
#define kMayUp            0x2841
#define kMayDown          0x2842
#define kJuneUp           0x2843
#define kJuneDown         0x2844
#define kJulyUp           0x2845
#define kJulyDown         0x2846
#define kAugustUp         0x2847
#define kAugustDown       0x2848

int far pascal StartDateDlgProc(HWND hDlg, unsigned short iMsg,
                                unsigned short wParam, long lParam)
{
    // WM_INITDIALOG stores the state in DWL_USER for later messages.
    StartDateDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        // WM_PAINT restores the arrow after drawing the background.
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitStartDateDlg(hDlg);
        HideCaret(0);
        return TRUE;

    case WM_DESTROY:
        dlgInfo = (StartDateDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        if (Main::cdROMversion)
            CloseMCI();
        return FALSE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        }
        else if (GetClassWord(wParam, GCW_HCURSOR)) {
            SetCursor(GetClassWord(wParam, GCW_HCURSOR));
            return TRUE;
        }
        else {
            return FALSE;
        }

    case OTM_SOUND_OFF:
        if (Main::cdROMversion)
            CloseMCI();
        break;

    case WM_ERASEBKGND:
        return TRUE;

    case WM_PAINT:
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        HDC hDC; hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        dlgInfo = (StartDateDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return FALSE;

    case WM_CTLCOLOR:
        // Let the dialog artwork show through the labels.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SelectObject(wParam, Main::hFont);
        SetTextColor(wParam, 0);
        SetBkMode(wParam, TRANSPARENT);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis; dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (StartDateDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            }
            else {
                switch (wParam) {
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
        case kMarch:
        case kApril:
        case kMay:
        case kJune:
        case kJuly:
        case kAugust:
            usergame->InitMonth(wParam - kMarch + march);
            PostMessage(GetParent(hDlg), OTM_SHOW_STORE, 0, 0);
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
            if (Main::soundOn)
                CloseMCI();
            break;
        case BTN_CANCEL:
            PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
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

// The modeless dialog owns its bitmap objects for as long as the
// player can still change the departure date.

// The month buttons and background come from the supplemental module.
// The application supplies Cancel and the two sound controls. Keep the
// bitmaps together so WM_PAINT can redraw the background independently
// of the buttons that Windows asks us to paint through WM_DRAWITEM.
void InitStartDateDlg(HWND hDlg)
{
    // Windows has already scaled the controls to the system font.
    // MapDlgControl uses both base units to undo that scaling.
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;
    StartDateDlgInfo *dlgInfo;

    SendMessage(hDlg, WM_SETFONT, Main::hFont, TRUE);

    // Leave a ten-pixel border on every side. As this is a child
    // window, its origin is already relative to the parent client area.
    // Preserve its position in the Z order when resizing it.
    GetClientRect(GetParent(hDlg), &parentRect);
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);

    // Map the template's text, month choices and command buttons.
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    MapDlgControl(hDlg, 0x57a, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x57b, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x57c, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x57d, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 0x57e, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kMarch, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kApril, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kMay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kJune, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kJuly, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kAugust, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);

    // WM_DESTROY releases these images when the player leaves the dialog.
    dlgInfo = new StartDateDlgInfo;
    if (!dlgInfo) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "StartDateDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    if (Main::cdROMversion) {
        dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
        dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
        dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
        dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
    }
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

    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 0x579);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
}
