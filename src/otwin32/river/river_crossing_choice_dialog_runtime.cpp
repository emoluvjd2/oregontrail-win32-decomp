// River-crossing conditions, available actions, and selection dialog.
#include <windows.h>
#include "../app/gendlg.h"
#include "../app/main.h"
#include <string.h>
#include <stdlib.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "river_conditions.h"

BOOL CALLBACK RiverMethodExpDlgProc(HWND, UINT, WPARAM, LPARAM);

enum RiverChoiceControl {
    kRiverDescription = 0x1162,
    kFord = 0x1168,
    kCaulk = 0x1169,
    kFerry = 0x116a,
    kGuide = 0x116b,
    kWait = 0x116c,
    kExplain = 0x131,
    kCancel = 0x12d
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

struct RiverDialogBounds : RECT {
    int Width() { return right - left; }
    int Height() { return bottom - top; }
    int CenterX() { return left + Width() / 2; }
    int CenterY() { return top + Height() / 2; }
};

#pragma intrinsic(strlen)
#pragma intrinsic(memset)
#pragma code_seg(".text")
enum RiverChoiceBitmap {
    kFordUp = 0x280b,
    kFordDown = 0x280c,
    kCaulkUp = 0x280e,
    kCaulkDown = 0x280f,
    kFerryUp = 0x2811,
    kFerryDown = 0x2812,
    kGuideUp = 0x2814,
    kGuideDown = 0x2815,
    kWaitUp = 0x2824,
    kWaitDown = 0x2825,
    kExplainUp = 0x2808,
    kExplainDown = 0x2809,
    kCancelUp = 0x2828,
    kCancelDown = 0x2829
};

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVDLG.CPP (Win16 21:5104).
BOOL CALLBACK RiverMethodDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    char numStr[20];
    char text[200];
    RiverDialogBounds rect;
    RiverDialogBounds parentRect;
    RiverDialogBounds dlgRect;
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
        MapDlg(
            GetParent(hDlg),
            hDlg,
            dlgXUnit,
            dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.CenterX();
        centerPt.y = parentRect.CenterY();
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x - dlgRect.Width() / 2,
            centerPt.y - dlgRect.Height() / 2,
            dlgRect.Width(),
            dlgRect.Height(),
            SWP_NOZORDER);

        i = kRiverDescription;
        do {
            MapDlgControl(
                hDlg,
                i,
                dlgXUnit,
                dlgYUnit);
            ++i;
        } while (i <= kWait);
        MapDlgControl(
            hDlg, kExplain, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, kCancel, dlgXUnit, dlgYUnit);

#include "river_method_init.inl"
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);

        memset(text, 0, sizeof(text));
        // Both Windows versions clear this separate buffer before formatting.
        // The formatter appends the numbers directly to text.
        memset(numStr, 0, sizeof(numStr));
        GetWindowTextA(GetDlgItem(hDlg, kRiverDescription), text, 199);
        _itoa(
            CLandmark::landmark->GetRiverWidth(),
            text + strlen(text),
            10);
        strncat(text, OT_TEXT_RIVER_WIDTH, 199 - strlen(text));
        _itoa(
            CLandmark::landmark->GetRiverDepth() / 10,
            text + strlen(text),
            10);
        strncat(text, ".", 199 - strlen(text));
        _itoa(
            CLandmark::landmark->GetRiverDepth() % 10,
            text + strlen(text),
            10);
        strncat(
            text,
            OT_TEXT_RIVER_DEPTH,
            199 - strlen(text));
        SetWindowTextA(GetDlgItem(hDlg, kRiverDescription), text);

        i = kFord;
        do {
            ResizeControl(
                hDlg,
                i,
                dlgInfo->fordUp.width,
                dlgInfo->fordUp.height);
            ++i;
        } while (i <= kWait);
        ResizeControl(
            hDlg, kExplain, dlgInfo->explainUp.width, dlgInfo->explainUp.height);
        ResizeControl(
            hDlg, kCancel, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);

        memset(text, 0, sizeof(text));
        LoadStringA(
            Main::hSuppInst,
            CLandmark::landmark->GetName(),
            text,
            199);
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
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_ERASEBKGND: {
        hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(
                hDC,
                &rect,
                Main::hBackBrush);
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
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

#include "river_method_buttons.inl"
        return 1;
    }

    case WM_COMMAND: {
        dlgInfo = (RiverMethodDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        switch ((unsigned short)wParam) {
        case kFord:
            *dlgInfo->which = 100;
            EndDialog(hDlg, 1);
            break;
        case kCaulk:
            *dlgInfo->which = 101;
            EndDialog(hDlg, 1);
            break;
        case kFerry:
            *dlgInfo->which = 102;
            EndDialog(hDlg, 1);
            break;
        case kGuide:
            *dlgInfo->which = 103;
            EndDialog(hDlg, 1);
            break;
        case kWait:
            *dlgInfo->which = 104;
            EndDialog(hDlg, 1);
            break;
        case kExplain:
            DialogBoxParamA(
                Main::hInstance,
                MAKEINTRESOURCE(0x00ee),
                hDlg,
                (DLGPROC)RiverMethodExpDlgProc,
                0);
            break;
        case kCancel:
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

#pragma optimize("", on)
#pragma code_seg()
