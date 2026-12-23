// TRVDLG.CPP. Choose how to cross the river or ask what each method involves.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "../app/gendlg.h"
#include "../app/main.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "river_conditions.h"
#include "rivmodel.h"
#include "../app/oregon.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../app/window_rect.h"

BOOL CALLBACK RiverMethodExpDlgProc(HWND, UINT, WPARAM, LPARAM);

enum {
    kRiverDescription = 4450, kFord = 4456, kCaulk, kFerry, kGuide, kWait,
    kFirstExplanation = 4461, kLastExplanation = 4465,
    kExplain = 305, kRiverHelp = 238,
    kFordUp = 0x280b, kFordDown, kCaulkUp = 0x280e, kCaulkDown,
    kFerryUp = 0x2811, kFerryDown, kGuideUp = 0x2814, kGuideDown,
    kWaitUp = 0x2824, kWaitDown, kExplainUp = 0x2808, kExplainDown
};

// Member names and order follow the Win16 debug records.
struct RiverMethodDlgInfo {
    short* which;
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
    DIBObj cancelUp;
    DIBObj cancelDown;
};

struct RiverMethodExpDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};

// The caller receives the chosen method through the pointer passed in
// WM_INITDIALOG. Cancel writes -1 and closes the dialog.
BOOL CALLBACK RiverMethodDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    char numStr[20];
    char text[200];
    RECT rect;
    RECT parentRect;
    RECT dlgRect;
    POINT centerPt;
    int dlgXUnit;
    int dlgYUnit;
    RiverMethodDlgInfo* dlgInfo;
    DRAWITEMSTRUCT* dis;
    HDC hDC;
    int i;

    switch (iMsg) {
    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        dlgInfo = new RiverMethodDlgInfo;
        if (dlgInfo == 0) {
            PostQuitMessage(0);
            return 0;
        }

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x - Width(dlgRect) / 2,
            centerPt.y - Height(dlgRect) / 2,
            Width(dlgRect),
            Height(dlgRect),
            SWP_NOZORDER);

        // The description and five methods share a range of control IDs.
        // Explain and Cancel have their own IDs outside that range.
        for (i = kRiverDescription; i <= kWait; ++i)
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kExplain, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

        dlgInfo->which = (short *)lParam;

        dlgInfo->fordUp.LoadRes(Main::hInstance, kFordUp);
        dlgInfo->fordDown.LoadRes(Main::hInstance, kFordDown);
        dlgInfo->caulkUp.LoadRes(Main::hInstance, kCaulkUp);
        dlgInfo->caulkDown.LoadRes(Main::hInstance, kCaulkDown);
        dlgInfo->ferryUp.LoadRes(Main::hInstance, kFerryUp);
        dlgInfo->ferryDown.LoadRes(Main::hInstance, kFerryDown);
        dlgInfo->indianUp.LoadRes(Main::hInstance, kGuideUp);
        dlgInfo->indianDown.LoadRes(Main::hInstance, kGuideDown);
        dlgInfo->waitUp.LoadRes(Main::hInstance, kWaitUp);
        dlgInfo->waitDown.LoadRes(Main::hInstance, kWaitDown);
        dlgInfo->explainUp.LoadRes(Main::hInstance, kExplainUp);
        dlgInfo->explainDown.LoadRes(Main::hInstance, kExplainDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);

        memset(text, 0, sizeof(text));
        // Both Windows versions clear this separate buffer before formatting.
        // The formatter appends the numbers directly to text.
        memset(numStr, 0, sizeof(numStr));
        GetWindowTextA(GetDlgItem(hDlg, kRiverDescription), text, sizeof text - 1);
        // The depth is stored in tenths of a foot. Put the quotient
        // and remainder on either side of the decimal point.
        itoa(CLandmark::landmark->GetRiverWidth(), text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_WIDTH, sizeof text - strlen(text) - 1);
        itoa(CLandmark::landmark->GetRiverDepth() / 10, text + strlen(text), 10);
        strncat(text, ".", sizeof text - strlen(text) - 1);
        itoa(CLandmark::landmark->GetRiverDepth() % 10, text + strlen(text), 10);
        strncat(text, OT_TEXT_RIVER_DEPTH, sizeof text - strlen(text) - 1);
        SetWindowTextA(GetDlgItem(hDlg, kRiverDescription), text);

        for (i = kFord; i <= kWait; ++i)
            ResizeControl(hDlg, i, dlgInfo->fordUp.width, dlgInfo->fordUp.height);
        ResizeControl(
            hDlg, kExplain, dlgInfo->explainUp.width, dlgInfo->explainUp.height);
        ResizeControl(
            hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);

        memset(text, 0, sizeof(text));
        LoadStringA(
            Main::hSuppInst,
            CLandmark::landmark->GetName(),
            text,
            sizeof text - 1);
        SetWindowTextA(hDlg, text);
        return 0;
    }

    case WM_DESTROY: {
        dlgInfo = (RiverMethodDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_ERASEBKGND: {
        hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        return 1;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (long)Main::hBackBrush;
    }
    case WM_DRAWITEM: {
        // Each button has a second bitmap to show while the mouse is down.
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kFord:
                dlgInfo->fordUp.Display(dis->hDC);
                break;
            case kCaulk:
                dlgInfo->caulkUp.Display(dis->hDC);
                break;
            case kFerry:
                dlgInfo->ferryUp.Display(dis->hDC);
                break;
            case kGuide:
                dlgInfo->indianUp.Display(dis->hDC);
                break;
            case kWait:
                dlgInfo->waitUp.Display(dis->hDC);
                break;
            case kExplain:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
            case BTN_CANCEL:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case kFord:
                    dlgInfo->fordDown.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkDown.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryDown.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianDown.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitDown.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kFord:
                    dlgInfo->fordUp.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkUp.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryUp.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianUp.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitUp.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }

    case WM_COMMAND: {
        dlgInfo = (RiverMethodDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        switch ((unsigned short)wParam) {
        case kFord:
            *dlgInfo->which = ford;
            EndDialog(hDlg, 1);
            break;
        case kCaulk:
            *dlgInfo->which = caulk;
            EndDialog(hDlg, 1);
            break;
        case kFerry:
            *dlgInfo->which = ferry;
            EndDialog(hDlg, 1);
            break;
        case kGuide:
            *dlgInfo->which = guide;
            EndDialog(hDlg, 1);
            break;
        case kWait:
            *dlgInfo->which = waitandsee;
            EndDialog(hDlg, 1);
            break;
        case kExplain:
            DialogBoxParamA(
                Main::hInstance,
                MAKEINTRESOURCE(kRiverHelp),
                hDlg,
                (DLGPROC)RiverMethodExpDlgProc,
                0);
            break;
        case BTN_CANCEL:
            *dlgInfo->which = -1;
            EndDialog(hDlg, 0);
            break;
        default:
            break;
        }
        return 1;
    }

    }

    return 0;
}

// Explain the five crossing options without changing the pending choice.
// Closing this dialog returns the player to the river method buttons.
BOOL CALLBACK RiverMethodExpDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    RECT rect;
    RECT parentRect;
    RECT dlgRect;
    POINT centerPt;
    int dlgXUnit;
    int dlgYUnit;
    RiverMethodExpDlgInfo* dlgInfo;
    DRAWITEMSTRUCT* dis;
    int i;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo = (RiverMethodExpDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        HDC hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND: {
        HDC messageDC = (HDC)wParam;

        SelectPalette(messageDC, Main::hPal, 0);
        RealizePalette(messageDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(messageDC, &rect, Main::hBackBrush);
        }
        return 1;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        // dis supplies the drawing surface and pressed state for the OK button.
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodExpDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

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
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        dlgInfo = new RiverMethodExpDlgInfo;
        if (dlgInfo == 0) {
            PostQuitMessage(0);
            return 0;
        }

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x - Width(dlgRect) / 2,
            centerPt.y - Height(dlgRect) / 2,
            Width(dlgRect),
            Height(dlgRect),
            SWP_NOZORDER);

        // These static controls explain fording, caulking, the ferry, hiring a
        // guide and waiting. Scale the text before fitting OK to its bitmap.
        for (i = kFirstExplanation; i <= kLastExplanation; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            EndDialog(hDlg, 0);
            break;
        }
        return 1;

    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (long)Main::hBackBrush;
    }
    }

    return 0;
}
