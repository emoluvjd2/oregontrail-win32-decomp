#include "whoami.h"
#include "main.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// WHOAMI.CPP, lines 348-395.
// Frame the occupation choices and Info button using their actual bounds.
// The font metrics supply the horizontal and vertical margins.
void PaintWhoAmIDlg(HWND hDlg)
{
    HPEN hPen;
    HPEN hOldPen;
    PAINTSTRUCT ps;
    TEXTMETRICA tm;
    RECT rect;
    POINT pt;
    RECT boxRect;
    HDC hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    WhoAmIDlgInfo* dlgInfo =
        (WhoAmIDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
    dlgInfo->backDIB.Display(hDC);

    GetClientRect(hDlg, &rect);
    GetTextMetricsA(hDC, &tm);
    GetWindowRect(GetDlgItem(hDlg, kFirstOccupation), &rect);
    pt.x = rect.left;
    pt.y = rect.top;
    ScreenToClient(hDlg, &pt);
    boxRect.left = pt.x - tm.tmMaxCharWidth / 2;
    boxRect.top = pt.y - tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kLastOccupation), &rect);
    pt.y = rect.bottom;
    ScreenToClient(hDlg, &pt);
    boxRect.bottom = pt.y + tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kInfo), &rect);
    pt.x = rect.right + tm.tmMaxCharWidth / 2;
    ScreenToClient(hDlg, &pt);
    boxRect.right = pt.x;

    hPen = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
    hOldPen = (HPEN)SelectObject(hDC, hPen);
    SelectObject(hDC, Main::hBackBrush);
    Rectangle(hDC, boxRect.left, boxRect.top, boxRect.right, boxRect.bottom);
    SelectObject(hDC, hOldPen);
    DeleteObject(hPen);

    if (IsChild(hDlg, GetActiveWindow()) || GetActiveWindow() == hDlg) {
        SetFocus(GetDlgItem(hDlg, kLeaderName));
    }
    EndPaint(hDlg, &ps);
}

#pragma optimize("", on)
