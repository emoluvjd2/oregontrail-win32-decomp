// Browse the Guide Book by page or index entry.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
// GB.CPP. The page viewer and its index share the selected page.

// The index can change the page while the book stays open.
void InitGuideBookPage(HWND hDlg, int page);

// Retain the index selection between visits.
static int current_item;


// The index has just two buttons. Each has a normal and pressed image.
struct GuideIndexDlgInfo {
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
};
// GuideIndexDlgInfo occupies 112 bytes in the Win16 build.

// Each button has a raised image and a pressed image. Only the CD
// version loads the images for the Play and Stop controls.
struct GuideDlgInfo {
    DIBObj prevUp, prevDown;
    DIBObj nextUp, nextDown;
    DIBObj indexUp, indexDown;
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
};
// GuideDlgInfo occupies 336 bytes in the Win16 build.

enum {
    kGuideIndexDialog = 0xfb, kGuidePageCount = 73, kMenuClose = 0x466,
    kGuideTitleBase = 2000, kGuideTextBase = 0x5654,
    kGuideBookContents = 310, kGuideBookPrevious = 315, kGuideBookNext = 316,
    kGuideBookBody = 23000, kGuideBookIndexList = 23001,
    kWaveNameLength = 21, kWaveSuffixLength = 5, kPageNumberLength = 3,
    kPageTitleLength = 30, kDialogTitleLength = 50
};


// Display the selected page and save the window position on close.
int far pascal GuideDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;
    HDC hDC;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    PAINTSTRUCT ps;
    DLGPROC dlgProcInstance;
    GuideDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return TRUE;

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Guide book", &newRect)) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = CenterX(parentRect);
            centerPt.y = CenterY(parentRect);
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                         centerPt.y - Height(dlgRect) / 2, Width(dlgRect),
                         Height(dlgRect), SWP_NOZORDER);
        } else {
            SetWindowPos(hDlg, 0, newRect.left, newRect.top, Width(dlgRect),
                         Height(dlgRect), SWP_NOZORDER);
        }

        if (Main::cdROMversion) {
            MapDlgControl(hDlg, kPlay, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, kStop, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, kGuideBookBody, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kGuideBookContents, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kGuideBookPrevious, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kGuideBookNext, dlgXUnit, dlgYUnit);

        // Keep the images alive as the reader turns pages.
        dlgInfo = new GuideDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "GuideBookDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        if (Main::cdROMversion) {
            dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
            dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
            dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
            dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
        }
        dlgInfo->prevUp.LoadRes(Main::hInstance, kPreviousUp);
        dlgInfo->prevDown.LoadRes(Main::hInstance, kPreviousDown);
        dlgInfo->nextUp.LoadRes(Main::hInstance, kNextUp);
        dlgInfo->nextDown.LoadRes(Main::hInstance, kNextDown);
        dlgInfo->indexUp.LoadRes(Main::hInstance, kContentsUp);
        dlgInfo->indexDown.LoadRes(Main::hInstance, kContentsDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);

        current_item = (int)lParam;
        if (current_item == 0)
            ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
        else
            ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
        if (current_item == kGuidePageCount - 1)
            ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
        else
            ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
        InitGuideBookPage(hDlg, current_item);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (GuideDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        Main::hNonModalChild1 = 0;
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Guide Book", &dlgRect);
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

    case WM_ACTIVATE:
        // Release the narration device while another window is active.
        if (!wParam) {
            if (Main::cdROMversion && Main::soundOn)
                CloseMCI();
        } else {
            InitGuideBookPage(hDlg, current_item);
        }
        return TRUE;

    case OTM_PAUSE:
        if (Main::cdROMversion && Main::soundOn)
            CloseMCI();
        return TRUE;

    case kMenuClose:
        InitGuideBookPage(hDlg, current_item);
        return TRUE;

    case WM_ERASEBKGND:
        RECT rect;
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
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
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns both images for each button.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (GuideDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kGuideBookPrevious:
                dlgInfo->prevUp.Display(dis->hDC);
                break;
            case kGuideBookNext:
                dlgInfo->nextUp.Display(dis->hDC);
                break;
            case kGuideBookContents:
                dlgInfo->indexUp.Display(dis->hDC);
                break;
            case kPlay:
                dlgInfo->playUp.Display(dis->hDC);
                break;
            case kStop:
                dlgInfo->stopUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kGuideBookPrevious:
                    dlgInfo->prevDown.Display(dis->hDC);
                    break;
                case kGuideBookNext:
                    dlgInfo->nextDown.Display(dis->hDC);
                    break;
                case kGuideBookContents:
                    dlgInfo->indexDown.Display(dis->hDC);
                    break;
                case kPlay:
                    dlgInfo->playDown.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Releasing the button restores its raised image.
                switch (wParam) {
                case kGuideBookPrevious:
                    dlgInfo->prevUp.Display(dis->hDC);
                    break;
                case kGuideBookNext:
                    dlgInfo->nextUp.Display(dis->hDC);
                    break;
                case kGuideBookContents:
                    dlgInfo->indexUp.Display(dis->hDC);
                    break;
                case kPlay:
                    dlgInfo->playUp.Display(dis->hDC);
                    break;
                case kStop:
                    dlgInfo->stopUp.Display(dis->hDC);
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
        switch (wParam) {
        case kPlay:
            if (Main::cdROMversion && Main::soundOn) {
                signed char filename[kWaveNameLength] = "gb";
                signed char ext[kWaveSuffixLength] = ".wav";
                signed char num[kPageNumberLength];
                itoa(current_item + 1, num, 10);
                strcat(filename, num);
                strcat(filename, ext);
                OpenMCI(hDlg, filename);
                PlayMCI();
            }
            break;
        case kStop:
            if (Main::cdROMversion && Main::soundOn)
                StopMCI();
            break;
        case kGuideBookContents:
            if (Main::cdROMversion && Main::soundOn)
                StopMCI();
            dlgProcInstance = MakeProcInstance(
                (FARPROC)GuideIndexDlgProc,
                Main::hInstance);
            DialogBox(Main::hSuppInst, MAKEINTRESOURCE(kGuideIndexDialog),
                      hDlg, dlgProcInstance);
            FreeProcInstance(dlgProcInstance);
            if (current_item == 0)
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            if (current_item == kGuidePageCount - 1)
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            InitGuideBookPage(hDlg, current_item);
            break;

        case kGuideBookPrevious:
            if (Main::cdROMversion && Main::soundOn)
                StopMCI();
            if (current_item > 0)
                --current_item;
            if (current_item == 0)
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            if (current_item == kGuidePageCount - 1)
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            InitGuideBookPage(hDlg, current_item);
            break;

        case kGuideBookNext:
            if (Main::cdROMversion && Main::soundOn)
                StopMCI();
            if (current_item < kGuidePageCount - 1)
                ++current_item;
            if (current_item == 0)
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            if (current_item == kGuidePageCount - 1)
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            else
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            InitGuideBookPage(hDlg, current_item);
            break;

        case BTN_OK:
            if (Main::cdROMversion && Main::soundOn)
                CloseMCI();
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// The viewer takes a page argument but reads the shared index current_item.
void InitGuideBookPage(HWND hDlg, int page)
{
    unsigned int hText;
    char *text;
    char title[kDialogTitleLength];
    // The same zero-based page index selects the body and its title.
    hText = LoadResource(Main::hSuppInst,
                         FindResource(Main::hSuppInst,
                                      (LPCSTR)(kGuideTextBase + current_item),
                                      RT_RCDATA));
    memset(title, 0, sizeof title);
    strcpy(title, OT_TEXT_GUIDE_HEADING);
    LoadString(Main::hSuppInst, kGuideTitleBase + current_item,
               title + strlen(title), kPageTitleLength);
    SetWindowText(hDlg, title);

    text = LockResource(hText);
    SetWindowText(GetDlgItem(hDlg, kGuideBookBody), text);
    GlobalUnlock(hText);
    FreeResource(hText);
}

// Highlight the title of the open page when the index appears.
int far pascal GuideIndexDlgProc(HWND hDlg, unsigned short iMsg,
                                 unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;
    HDC hDC;
    RECT dlgRect, parentRect;
    POINT centerPt;
    PAINTSTRUCT ps;
    GuideIndexDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return TRUE;

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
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

        MapDlgControl(hDlg, kGuideBookIndexList, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        signed char text[kPageTitleLength];

        SendDlgItemMessage(hDlg, kGuideBookIndexList, WM_SETFONT, Main::hFont, 0);
        for (int i = 0; i < kGuidePageCount; i++) {
            LoadString(Main::hSuppInst, kGuideTitleBase + i, text, sizeof(text));
            SendDlgItemMessage(hDlg, kGuideBookIndexList, LB_ADDSTRING, 0, (long)text);
        }
        SetWindowText(hDlg, "Guide Book Index");
        SendDlgItemMessage(hDlg, kGuideBookIndexList, LB_SETCURSEL, current_item, 0);

        dlgInfo = new GuideIndexDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "GuideBookDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);

        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (GuideIndexDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;

    case WM_ERASEBKGND:
        RECT rect;
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(wParam, &rect, Main::hBackBrush);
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
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns both images for each button.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (GuideIndexDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
                // Releasing the button restores its raised image.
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
        switch (wParam) {
        case BTN_OK:
            current_item = (int)SendDlgItemMessage(hDlg, kGuideBookIndexList, LB_GETCURSEL, 0, 0);
            EndDialog(hDlg, 1);
            break;
        case BTN_CANCEL:
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
