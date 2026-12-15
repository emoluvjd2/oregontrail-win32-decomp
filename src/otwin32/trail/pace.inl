// TRVDLG.CPP, lines 1339-1545. Win16 21:3338, Win95 0x4206a0.
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../app/oregon.h"
#include <string.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include <windows.h>
#include "../app/gendlg.h"

#pragma intrinsic(memset)

enum PaceControls {
    kSteady = 0xfde,
    kStrenuous = 0xfdf,
    kGrueling = 0xfe0,
    kSteadyLabel = 0x1263,
    kStrenuousLabel = 0x1265,
    kGruelingLabel = 0x1267
};

// Show the three travel paces and return the selected index through
// the caller's pointer. Cancel returns -1 so the current pace is preserved.
// In the Win16 symbols the dialog record is local. VC4 requires it at
// file scope to generate the constructors and destructors for its bitmaps.

// The dialog owns the button images. The caller owns *which, where
// the three paces return 0 through 2 and Cancel returns -1.
struct PaceDlgInfo {
    int *which;
    DIBObj steadyUpDIB;
    DIBObj steadyDownDIB;
    DIBObj strenuousUpDIB;
    DIBObj strenuousDownDIB;
    DIBObj gruelingUpDIB;
    DIBObj gruelingDownDIB;
    DIBObj cancelUp;
    DIBObj cancelDown;
};

typedef char PaceDlgInfoSizeCheck[sizeof(PaceDlgInfo) == 0x144 ? 1 : -1];

enum {
    kSteadyUpDIB = 0x1022,
    kSteadyDownDIB = 0x1023,
    kStrenuousUpDIB = 0x1025,
    kStrenuousDownDIB = 0x1026,
    kGruelingUpDIB = 0x1028,
    kGruelingDownDIB = 0x1029
};

static inline void SetBusyCursor(int busy)
{
    Main::working = busy;
    SetCursor(LoadCursor(NULL, busy ? IDC_WAIT : IDC_ARROW));
}

#pragma optimize("s", off)
#pragma optimize("t", on)

BOOL CALLBACK ChangePaceDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    int i, dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect, newRect;
    POINT centerPt;
    PaceDlgInfo* dlgInfo;
    RECT rect;
    HDC hDC;
    PAINTSTRUCT ps;
    int id;
    DRAWITEMSTRUCT* dis;

    switch (iMsg) {
    case WM_INITDIALOG:
        SetBusyCursor(TRUE);

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        if (!GetLastDlgLoc("Pace Dialog", &newRect)) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
            centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(hDlg, NULL, centerPt.x + (dlgRect.left - dlgRect.right) / 2,
                         centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
                         dlgRect.right - dlgRect.left, dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        } else {
            SetWindowPos(hDlg, NULL, newRect.left, newRect.top,
                         dlgRect.right - dlgRect.left, dlgRect.bottom - dlgRect.top, SWP_NOZORDER);
        }

        for (i = kSteadyUpDIB; i <= kGruelingLabel; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        dlgInfo = new PaceDlgInfo;
        if (!dlgInfo) {
            // Both dialogs reuse the Trail Divides caption on allocation failure.
            MessageBox(GetParent(hDlg),
                        OT_TEXT_LOCAL_ALLOC_PERIOD,
                        "Trail Divides", MB_OK);
            PostQuitMessage(0);
            // The original falls through to the initialization below.
        }
        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->steadyUpDIB.LoadRes(Main::hInstance, kSteadyUpDIB);
        dlgInfo->steadyDownDIB.LoadRes(Main::hInstance, kSteadyDownDIB);
        dlgInfo->strenuousUpDIB.LoadRes(Main::hInstance, kStrenuousUpDIB);
        dlgInfo->strenuousDownDIB.LoadRes(Main::hInstance, kStrenuousDownDIB);
        dlgInfo->gruelingUpDIB.LoadRes(Main::hInstance, kGruelingUpDIB);
        dlgInfo->gruelingDownDIB.LoadRes(Main::hInstance, kGruelingDownDIB);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        dlgInfo->which = (int *)lParam;
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        for (i = kSteady; i <= kGrueling; ++i)
            ResizeControl(hDlg, i, dlgInfo->steadyUpDIB.width, dlgInfo->steadyUpDIB.height);
        ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Pace Dialog", &dlgRect);
        if (dlgInfo)
            delete dlgInfo;
        SetBusyCursor(FALSE);
        return TRUE;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working, (HWND)wParam);

    case WM_ERASEBKGND:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        SetBusyCursor(TRUE);
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        SetBusyCursor(FALSE);
        return TRUE;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        id = GetWindowLongA((HWND)lParam, GWL_ID);
        if (id == kSteadyLabel || id == kStrenuousLabel || id == kGruelingLabel)
            SelectObject(hDC, Main::hSmallFont);
        else
            SelectObject(hDC, Main::hFont);
        return (BOOL)Main::hBackBrush;

    case WM_DRAWITEM:
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kSteady:
                dlgInfo->steadyUpDIB.Display(dis->hDC);
                break;
            case kStrenuous:
                dlgInfo->strenuousUpDIB.Display(dis->hDC);
                break;
            case kGrueling:
                dlgInfo->gruelingUpDIB.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kSteady:
                    dlgInfo->steadyDownDIB.Display(dis->hDC);
                    break;
                case kStrenuous:
                    dlgInfo->strenuousDownDIB.Display(dis->hDC);
                    break;
                case kGrueling:
                    dlgInfo->gruelingDownDIB.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kSteady:
                    dlgInfo->steadyUpDIB.Display(dis->hDC);
                    break;
                case kStrenuous:
                    dlgInfo->strenuousUpDIB.Display(dis->hDC);
                    break;
                case kGrueling:
                    dlgInfo->gruelingUpDIB.Display(dis->hDC);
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
        dlgInfo = (PaceDlgInfo*)GetWindowLong(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kSteady:
            *dlgInfo->which = 0;
            EndDialog(hDlg, TRUE);
            break;
        case kStrenuous:
            *dlgInfo->which = 1;
            EndDialog(hDlg, TRUE);
            break;
        case kGrueling:
            *dlgInfo->which = 2;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, TRUE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

#pragma optimize("", on)
