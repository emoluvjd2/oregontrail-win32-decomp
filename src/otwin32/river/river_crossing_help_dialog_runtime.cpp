#include "../app/main.h"
#include "../app/gendlg.h"
// River-crossing help dialog and its close-button bitmaps.
#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"

enum { kCloseButton = 300 };

struct RiverMethodExpDlgInfo {
    DIBObj okUp;
    DIBObj okDown;

    void DrawNormal(HDC hDC) {
        okUp.Display(hDC, 0, 0);
    }

    void DrawPressed(HDC hDC) {
        okDown.Display(hDC, 0, 0);
    }
};

struct RiverDialogBounds : RECT {
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
    int CenterX() const { return left + Width() / 2; }
    int CenterY() const { return top + Height() / 2; }
};

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma optimize("w", on)

// TRVDLG.CPP (Win16 21:5cf1).
// Explain the five crossing options without changing the pending choice.
// Closing this dialog returns the player to the river method buttons.
BOOL CALLBACK RiverMethodExpDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    RECT rect;
    RiverDialogBounds parentRect;
    RiverDialogBounds dlgRect;
    POINT centerPt;
    int dlgXUnit;
    int dlgYUnit;
    RiverMethodExpDlgInfo* dlgInfo;
    DRAWITEMSTRUCT* dis;
    HDC hDC;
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
        HCURSOR (WINAPI *load_cursor)(HINSTANCE, LPCSTR) = LoadCursorA;
        HDC paint_dc = BeginPaint(hDlg, &ps);
        SelectPalette(paint_dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(paint_dc);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(load_cursor(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND: {
        HDC message_dc = (HDC)wParam;

        SelectPalette(message_dc, Main::hPal, 0);
        RealizePalette(message_dc);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(
                message_dc,
                &rect,
                Main::hBackBrush);
        }
        return 1;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_DRAWITEM: {
        // dis supplies the drawing surface and pressed state for the OK button.
        dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (RiverMethodExpDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kCloseButton:
                dlgInfo->DrawNormal(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kCloseButton:
                    dlgInfo->DrawPressed(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kCloseButton:
                    dlgInfo->DrawNormal(dis->hDC);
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

        // These static controls explain fording, caulking, the ferry, hiring a
        // guide and waiting. Scale the text before fitting OK to its bitmap.
        for (i = 0x116d; i <= 0x1171; ++i) {
            MapDlgControl(
                hDlg,
                i,
                dlgXUnit,
                dlgYUnit);
        }
        MapDlgControl(
            hDlg, kCloseButton, dlgXUnit, dlgYUnit);

        dlgInfo->okUp.LoadRes(Main::hInstance, 0x2826);
        dlgInfo->okDown.LoadRes(Main::hInstance, 0x2827);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(
            hDlg,
            kCloseButton,
            dlgInfo->okUp.width,
            dlgInfo->okUp.height);
        SetFocus(GetDlgItem(hDlg, kCloseButton));
        SendMessageA(hDlg, DM_SETDEFID, kCloseButton, 0);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kCloseButton:
            EndDialog(hDlg, 0);
            break;
        }
        return 1;

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;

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

#pragma optimize("", on)
#pragma code_seg()
