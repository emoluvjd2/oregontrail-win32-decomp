// Turn the pages of the introduction.
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"


// INTRO.CPP. The page index starts at zero for the first text resource.
static int current_item;

// DWL_USER points to the normal and pressed images for all three buttons.
struct IntroDlgInfo {
    DIBObj prevUp, prevDown;
    DIBObj nextUp, nextDown;
    DIBObj okUp, okDown;
};

enum { kIntroPrevious = 311, kIntroNext = 312,
       kIntroText = 32000, kIntroFirstPage = 32001 };

int far pascal IntroDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    // Convert control positions from dialog units to pixels.
    int dlgXUnit, dlgYUnit;
    HDC hDC;
    RECT dlgRect, parentRect;
    POINT centerPt;
    PAINTSTRUCT ps;

    HGLOBAL hText;
    LPSTR text;
    IntroDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        MapDlgControl(hDlg, kIntroText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kIntroPrevious, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kIntroNext, dlgXUnit, dlgYUnit);

        // The first page has no Previous button.
        current_item = 0;
        ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_HIDE);

        hText = LoadResource(Main::hInstance,
            FindResource(Main::hInstance, (LPCSTR)kIntroFirstPage, RT_RCDATA));
        text = (LPSTR)LockResource(hText);
        SetWindowText(GetDlgItem(hDlg, kIntroText), text);
        UnlockResource(hText);
        FreeResource(hText);

        dlgInfo = new IntroDlgInfo;
        if (dlgInfo == 0) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC,
                       "IntroDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->prevUp.LoadRes(Main::hInstance, kPreviousUp);
        dlgInfo->prevDown.LoadRes(Main::hInstance, kPreviousDown);
        dlgInfo->nextUp.LoadRes(Main::hInstance, kNextUp);
        dlgInfo->nextDown.LoadRes(Main::hInstance, kNextDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (IntroDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;

    case WM_ERASEBKGND:
        RECT rect;
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        if (GetUpdateRect(hDlg, &rect, 0) != 0)
            FillRect((HDC)wParam, &rect, Main::hBackBrush);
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
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    // Each button has a different bitmap while it is pressed.
    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
        dlgInfo = (IntroDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kIntroPrevious:
                dlgInfo->prevUp.Display(dis->hDC);
                break;
            case kIntroNext:
                dlgInfo->nextUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kIntroPrevious:
                    dlgInfo->prevDown.Display(dis->hDC);
                    break;
                case kIntroNext:
                    dlgInfo->nextDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Releasing the button restores its normal image.
                switch (wParam) {
                case kIntroPrevious:
                    dlgInfo->prevUp.Display(dis->hDC);
                    break;
                case kIntroNext:
                    dlgInfo->nextUp.Display(dis->hDC);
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
        switch (LOWORD(wParam)) {
        case kIntroPrevious:
            Main::working = 1;
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            if (current_item > 0)
                --current_item;
            if (current_item <= 0)
                ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, kIntroNext), SW_SHOW);
            hText = LoadResource(Main::hInstance,
                FindResource(Main::hInstance, (LPCSTR)(kIntroFirstPage + current_item), RT_RCDATA));
            text = (LPSTR)LockResource(hText);
            SetWindowText(GetDlgItem(hDlg, kIntroText), text);
            UnlockResource(hText);
            FreeResource(hText);
            Main::working = 0;
            SetCursor(LoadCursor(NULL, IDC_ARROW));
            break;

        case kIntroNext:
            Main::working = 1;
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            if (current_item < 2)
                ++current_item;
            if (current_item >= 2)
                ShowWindow(GetDlgItem(hDlg, kIntroNext), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, kIntroPrevious), SW_SHOW);
            hText = LoadResource(Main::hInstance,
                FindResource(Main::hInstance, (LPCSTR)(kIntroFirstPage + current_item), RT_RCDATA));
            text = (LPSTR)LockResource(hText);
            SetWindowText(GetDlgItem(hDlg, kIntroText), text);
            UnlockResource(hText);
            FreeResource(hText);
            Main::working = 0;
            SetCursor(LoadCursor(NULL, IDC_ARROW));
            break;

        case BTN_OK:
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
