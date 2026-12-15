#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/gendlg.h"
#include <stddef.h>
#include "../app/main.h"
#include "../app/oregon.h"

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "hunt_outcome.h"
#include "../trail/usergame.h"
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma intrinsic(strlen, strcat, memset)

void PaintHuntResultsDlg(HWND hDlg, const HuntResultsInfo* hr);

#pragma pack(push, 1)
struct HuntResultsDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    const HuntResultsInfo* hr;
};
#pragma pack(pop)

typedef char HuntResultsSizeCheck[
    sizeof(HuntResultsDlgInfo) == 0x54 ? 1 : -1];
typedef char HuntResultsDownCheck[
    offsetof(HuntResultsDlgInfo, okDown) == 0x28 ? 1 : -1];
typedef char HuntResultsDataCheck[
    offsetof(HuntResultsDlgInfo, hr) == 0x50 ? 1 : -1];

static inline HuntResultsDlgInfo* GetResults(HWND hDlg)
{
    return (HuntResultsDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
}

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP, lines 313-419.
// Keep the caller's results in the dialog state for subsequent repaints.
// The dialog owns the two images for the OK button.
BOOL CALLBACK HuntResultsDlgProc(
    HWND hDlg,
    UINT iMsg,
    WPARAM wParam,
    LPARAM lParam)
{
    HuntResultsDlgInfo* dlgInfo;
    RECT dlgRect;
    POINT centerPt;
    RECT parentRect;

    switch (iMsg) {
    default:
    unhandled:
        return 0;

    case WM_PAINT:
        dlgInfo = GetResults(hDlg);
        PaintHuntResultsDlg(hDlg, dlgInfo->hr);
        return 1;

    case WM_DESTROY:
        dlgInfo = GetResults(hDlg);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        goto unhandled;

    case WM_ERASEBKGND:
        {
            HDC dc = (HDC)wParam;

            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            if (GetUpdateRect(hDlg, &dlgRect, 0) != 0) {
                FillRect(
                    dc,
                    &dlgRect,
                    Main::hBackBrush);
            }
            return 1;
        }

    case WM_DRAWITEM:
        {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;

            dlgInfo = GetResults(hDlg);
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

            default:
                break;
            }
            return 1;
        }

    case WM_INITDIALOG:
        {
            GetWindowRect(hDlg, &dlgRect);
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = parentRect.left +
                (parentRect.right - parentRect.left) / 2;
            centerPt.y = parentRect.top +
                (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(
                hDlg,
                0,
                centerPt.x + (dlgRect.left - dlgRect.right) / 2,
                centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top,
                SWP_NOZORDER);

            dlgInfo = new HuntResultsDlgInfo;
            if (dlgInfo == 0) {
                MessageBoxA(
                    GetParent(hDlg),
                    OT_TEXT_DIALOG_ALLOC,
                    "HuntResultsDlgProc", MB_OK);
                PostQuitMessage(0);
                goto unhandled;
            }

            dlgInfo->hr = (const HuntResultsInfo*)lParam;
            dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
            dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
            ResizeControl(
                hDlg,
                BTN_OK,
                dlgInfo->okUp.width,
                dlgInfo->okUp.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
            goto unhandled;
        }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            EndDialog(hDlg, 0);
            return 1;
        }
        goto unhandled;

    case WM_CTLCOLORDLG:
        {
            HDC dc = (HDC)wParam;

            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, 0);
            SelectObject(dc, Main::hFont);
            return (int)Main::hBackBrush;
        }
    }
}

#pragma optimize("", on)

static inline void AppendResourceText(char* text, unsigned int theString)
{
    LoadStringA(
        Main::hInstance,
        theString,
        text + strlen(text),
        200 - strlen(text));
}

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP, lines 429-531.
// Use the wrapped height of each paragraph to position the next one.
// The resource strings account for zero, one and plural counts.
void PaintHuntResultsDlg(HWND hDlg, const HuntResultsInfo* hr)
{
    HDC hDC;
    char numStr[20];
    RECT dlgRect;
    char text[200];
    TEXTMETRICA tm;
    PAINTSTRUCT ps;
    unsigned int theString;
    int textHeight;

    hDC = BeginPaint(hDlg, &ps);
    GetClientRect(hDlg, &dlgRect);
    GetTextMetricsA(hDC, &tm);
    SetBkMode(hDC, TRANSPARENT);

    if (hr->poundsShot != 0) {
        memset(numStr, 0, sizeof(numStr));
        _itoa(hr->poundsShot, numStr, 10);
        theString = hr->poundsShot == 1 ? 0x3b9 : 0x3b8;
        LoadStringA(Main::hInstance, 0x3b7, text, sizeof(text));
        strcat(text, numStr);
        AppendResourceText(text, theString);
    } else {
        LoadStringA(Main::hInstance, 0x3b6, text, sizeof(text));
    }

    if (hr->poundsShot == hr->poundsAccumulated) {
        strcat(text, ".");
    } else if (hr->poundsAccumulated < hr->poundsCarriedBack) {
        if (hr->poundsAccumulated == 0) {
            AppendResourceText(text, 0x3be);
        } else {
            memset(numStr, 0, sizeof(numStr));
            _itoa(hr->poundsAccumulated, numStr, 10);
            theString = hr->poundsAccumulated == 1 ? 0x3c1 : 0x3c0;
            AppendResourceText(text, 0x3bf);
            strcat(text, numStr);
            AppendResourceText(text, theString);
        }
    } else if (hr->poundsShot > hr->poundsAccumulated) {
        memset(numStr, 0, sizeof(numStr));
        _itoa(hr->poundsAccumulated, numStr, 10);
        AppendResourceText(text, 0x3ba);
        strcat(text, numStr);
        AppendResourceText(text, 0x3bb);

        if (CUserGame::usergame->PeopleCount() > 1) {
            AppendResourceText(text, 0x3bc);
        } else {
            AppendResourceText(text, 0x3bd);
        }
    }

    textHeight = DrawTextA(
        hDC,
        text,
        strlen(text),
        &dlgRect,
        DT_CENTER | DT_WORDBREAK);
    dlgRect.top += tm.tmHeight + textHeight;

    memset(text, 0, sizeof(text));
    if (hr->bulletsUsed != 0) {
        memset(numStr, 0, sizeof(numStr));
        _itoa(hr->bulletsUsed, numStr, 10);
        LoadStringA(Main::hInstance, 0x3c2, text, sizeof(text));
        strcat(text, numStr);
        theString = hr->bulletsUsed == 1 ? 0x3c4 : 0x3c3;
        AppendResourceText(text, theString);
    } else {
        LoadStringA(Main::hInstance, 0x3c5, text, sizeof(text));
    }

    textHeight = DrawTextA(
        hDC,
        text,
        strlen(text),
        &dlgRect,
        DT_CENTER | DT_WORDBREAK);
    if (hr->poundsShot > 0) {
        dlgRect.top += tm.tmHeight + textHeight;
        memset(text, 0, sizeof(text));
        LoadStringA(Main::hInstance, 0x3c6, text, sizeof(text));
        DrawTextA(hDC, text, strlen(text), &dlgRect, DT_CENTER | DT_WORDBREAK);
    }

    EndPaint(hDlg, &ps);
}

#pragma optimize("", on)
