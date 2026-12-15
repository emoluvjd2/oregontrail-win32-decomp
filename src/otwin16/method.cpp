#ifndef OTWIN_GROUPED
#include "trvhelp.h"
#endif
#include "gamevars.h"
#include "landmark.h"
#ifndef OTWIN_GROUPED
#include "trail/route.h"
#endif
#include "rivmodel.h"
#include <stdlib.h>
#include <string.h>

int far pascal RiverMethodExpDlgProc(HWND, unsigned short, unsigned short, long);
enum {
    kRiverDescription = 0x1162, kFord = 0x1168, kCaulk, kFerry, kGuide, kWait,
    kExplain = 305, kCancel = BTN_CANCEL,
    kFordUp = 0x280b, kFordDown, kCaulkUp = 0x280e, kCaulkDown,
    kFerryUp = 0x2811, kFerryDown, kGuideUp = 0x2814, kGuideDown,
    kWaitUp = 0x2824, kWaitDown, kExplainUp = 0x2808, kExplainDown
};

// Return the chosen crossing through *which. Cancel writes -1.
int far pascal RiverMethodDlgProc(HWND hDlg, unsigned short iMsg,
                                  unsigned short wParam, long lParam)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, parentRect;
    POINT centerPt;
    signed char text[200];
    signed char numStr[20];
    struct RiverMethodDlgInfo {
        short *which;
        DIBObj fordUp;
        DIBObj fordDown;
        DIBObj caulkUp;
        DIBObj caulkDown;
        DIBObj ferryUp;
        DIBObj ferryDown;
        DIBObj indianUp;
        DIBObj indianDown;
        DIBObj waitUp;
        DIBObj waitDown;
        DIBObj explainUp;
        DIBObj explainDown;
        DIBObj cancelUp, cancelDown;
    };
#ifndef OTWIN_GROUPED
    CHECK_DIALOG_SIZE(RiverMethodDlgInfo, 396);
#endif
    RiverMethodDlgInfo *dlgInfo;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgInfo = new RiverMethodDlgInfo;
        if (!dlgInfo) {
            PostQuitMessage(0);
            return FALSE;
        }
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

        for (i = kRiverDescription; i <= kWait; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kExplain, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
#include "river/river_method_init.inl"
        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        // Both versions clear numStr but append each number directly to text.
        memset(text, 0, sizeof text);
        memset(numStr, 0, sizeof numStr);
        GetWindowText(GetDlgItem(hDlg, kRiverDescription), text, sizeof text - 1);
        itoa(Route::landmark->GetRiverWidth(), text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_WIDTH, sizeof text - strlen(text) - 1);
        itoa(Route::landmark->GetRiverDepth() / 10, text + strlen(text), 10);
        strncat(text, ".", sizeof text - strlen(text) - 1);
        itoa(Route::landmark->GetRiverDepth() % 10, text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_DEPTH, sizeof text - strlen(text) - 1);
        SetWindowText(GetDlgItem(hDlg, kRiverDescription), text);

        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, Route::landmark->GetName(), text, sizeof text - 1);
        SetWindowText(hDlg, text);

        return FALSE;

    case WM_DESTROY:
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_PAINT:
        HDC hDC;
        PAINTSTRUCT ps;
#include "trvpaint.inl"

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hSmallFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "trvdraw.inl"
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
#include "river/river_method_buttons.inl"
        return TRUE;

    case WM_COMMAND:
        dlgInfo = (RiverMethodDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kFord:
            *dlgInfo->which = ford;
            EndDialog(hDlg, TRUE);
            break;
        case kCaulk:
            *dlgInfo->which = caulk;
            EndDialog(hDlg, TRUE);
            break;
        case kFerry:
            *dlgInfo->which = ferry;
            EndDialog(hDlg, TRUE);
            break;
        case kGuide:
            *dlgInfo->which = guide;
            EndDialog(hDlg, TRUE);
            break;
        case kWait:
            *dlgInfo->which = waitandsee;
            EndDialog(hDlg, TRUE);
            break;
        case kExplain:
            DLGPROC dlgProcInst;

            // The explanation leaves the current choice unchanged.
            dlgProcInst = MakeProcInstance((FARPROC)RiverMethodExpDlgProc, Main::hInstance);
            DialogBox(Main::hInstance, MAKEINTRESOURCE(238),
                      hDlg, dlgProcInst);
            FreeProcInstance(dlgProcInst);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, FALSE);
            break;
        }
        return TRUE;
    }
    return FALSE;
}
