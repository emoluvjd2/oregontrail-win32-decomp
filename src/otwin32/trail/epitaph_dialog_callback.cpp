#define STRICT
#include "../graphics/dialog_bitmap_ids.h"
#include "../app/main.h"
#include "epitaph_dialog_callback.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../app/gendlg.h"
#include "graves.h"
#include "usergame.h"
#include <string.h>
#pragma intrinsic(memset, strlen, strcat)

#pragma pack(push, 1)
// Each open epitaph dialog owns both states of the OK and Cancel buttons.
struct EpitaphDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj cancelUp;
    DIBObj cancelDown;
};
#pragma pack(pop)

#pragma optimize("s", off)
#pragma optimize("t", on)

// DEATH.CPP (Win16 30:0817).
// Collect the epitaph for the party leader. OK saves the grave and
// Cancel discards the edit. Both buttons close the dialog with result zero.
BOOL CALLBACK EpitaphDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    char text[45];
    RECT parentRect;
    RECT dlgRect;
    POINT pt;
    int result;

    switch (iMsg) {
    case WM_PAINT:
        {
            HDC hDC;
            PAINTSTRUCT ps;
            RECT rect;

            Main::working = 1;
            SetCursor(LoadCursorA(0, IDC_WAIT));
            hDC = BeginPaint(hDlg, &ps);
            SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), 0);
            UnrealizeObject(static_cast<HPALETTE>(Main::hPal));
            RealizePalette(hDC);
            SetTextColor(hDC, 0);
            SelectObject(hDC, Main::hSmallFont);
            GetClientRect(hDlg, &rect);
            FillRect(
                hDC,
                &rect,
                static_cast<HBRUSH>(Main::hBackBrush));
            EndPaint(hDlg, &ps);
            Main::working = 0;
            SetCursor(LoadCursorA(0, IDC_ARROW));
            result = 1;
        }
        break;

    case WM_DESTROY:
        {
            EpitaphDlgInfo* dlgInfo = (EpitaphDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
            if (dlgInfo != 0) {
                delete dlgInfo;
            }
            result = 1;
        }
        break;

    case WM_SETCURSOR:
        result = SelectDialogCursor(Main::working, (HWND)wParam);
        break;

    case WM_ERASEBKGND:
        result = 0;
        break;

    case WM_INITDIALOG:
        {
            EpitaphDlgInfo* dlgInfo;
            int dlgXUnit;
            int dlgYUnit;
            int prefixCapacity;

            Main::working = 1;
            SetCursor(LoadCursorA(0, IDC_WAIT));
            Main::hNonModalDlg = hDlg;

            dlgXUnit = LOWORD(GetDialogBaseUnits());
            dlgYUnit = HIWORD(GetDialogBaseUnits());
            MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

            GetClientRect(GetParent(hDlg), &parentRect);
            GetWindowRect(hDlg, &dlgRect);
            pt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
            pt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &pt);
            SetWindowPos(
                hDlg,
                0,
                pt.x + (dlgRect.left - dlgRect.right) / 2,
                pt.y + (dlgRect.top - dlgRect.bottom) / 2,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top,
                SWP_NOZORDER);

            memset(text, 0, sizeof(text));
            // Leave room for the leader's name after the caption from the dialog template.
            prefixCapacity = 44 - (int)strlen(CUserGame::usergame->GetName(0));
            GetWindowTextA(GetDlgItem(hDlg, 18011), text, prefixCapacity);
            strcat(text, CUserGame::usergame->GetName(0));
            SetWindowTextA(GetDlgItem(hDlg, 18011), text);
            memset(text, 0, sizeof(text));

            MapDlgControl(hDlg, 18010, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, 18011, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, 18013, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, 300, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, 301, dlgXUnit, dlgYUnit);

            PostMessageA(GetDlgItem(hDlg, 18013), EM_LIMITTEXT, 44, 0);
            PostMessageA(GetDlgItem(hDlg, 18013), WM_SETFONT, (WPARAM)Main::hFont, 0);
            SetFocus(GetDlgItem(hDlg, 18013));

            dlgInfo = new EpitaphDlgInfo;
            if (dlgInfo == 0) {
                MessageBoxA(
                    GetParent(hDlg),
                    OT_TEXT_DIALOG_ALLOC,
                    "EpitaphDlgProc", MB_OK);
                PostQuitMessage(0);
                result = 0;
                break;
            }

            dlgInfo->okUp.LoadRes(static_cast<HINSTANCE>(Main::hInstance), kOKUp);
            dlgInfo->okDown.LoadRes(static_cast<HINSTANCE>(Main::hInstance), kOKDown);
            dlgInfo->cancelUp.LoadRes(static_cast<HINSTANCE>(Main::hInstance), kCancelUp);
            dlgInfo->cancelDown.LoadRes(static_cast<HINSTANCE>(Main::hInstance), kCancelDown);

            ResizeControl(hDlg, 300, dlgInfo->okUp.width, dlgInfo->okUp.height);
            ResizeControl(hDlg, 301, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
            SetFocus(GetDlgItem(hDlg, 18013));
            SendMessageA(hDlg, DM_SETDEFID, 300, 0);
            result = 0;
        }
        break;

    case WM_DRAWITEM:
        {
            DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
            EpitaphDlgInfo* dlgInfo = (EpitaphDlgInfo*)GetWindowLongA(hDlg, DWL_USER);

            SelectPalette(dis->hDC, static_cast<HPALETTE>(Main::hPal), 0);
            RealizePalette(dis->hDC);

            switch (dis->itemAction) {
            case ODA_DRAWENTIRE:
                switch (wParam) {
                case 300:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;

                case 301:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;

                default:
                    break;
                }
                break;

            case ODA_SELECT:
                if ((dis->itemState & ODS_SELECTED) != 0) {
                    switch (wParam) {
                    case 300:
                        dlgInfo->okDown.Display(dis->hDC);
                        break;

                    case 301:
                        dlgInfo->cancelDown.Display(dis->hDC);
                        break;

                    default:
                        break;
                    }
                } else {
                    switch (wParam) {
                    case 300:
                        dlgInfo->okUp.Display(dis->hDC);
                        break;

                    case 301:
                        dlgInfo->cancelUp.Display(dis->hDC);
                        break;

                    default:
                        break;
                    }
                }
                break;

            default:
                break;
            }
            result = 1;
        }
        break;

    case WM_COMMAND:
        {
            unsigned int id = wParam & 0xffff;

            if (id != 300) {
                if (id != 301) {
                    result = 1;
                    break;
                }
            } else {
                char* textPtr;

                GetWindowTextA(GetDlgItem(hDlg, 18013), text, sizeof(text));
                // The grave stores one line. Each CR or LF takes up one space.
                textPtr = text;
                while (*textPtr != '\0') {
                    if (*textPtr == '\n' || *textPtr == '\r') {
                        *textPtr = ' ';
                    }
                    ++textPtr;
                }
                CGrave::grave->SaveGrave(text);
            }
            EndDialog(hDlg, 0);
            result = 1;
        }
        break;

    case WM_CTLCOLORDLG:
        {
            HDC hDC = (HDC)wParam;

            SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), 0);
            RealizePalette(hDC);
            SelectObject(hDC, Main::hFont);
        }
        goto epitaph_dialog_brush_result;

    case WM_CTLCOLORSTATIC:
        {
            HDC hDC = (HDC)wParam;
            void* font;

            SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), 0);
            RealizePalette(hDC);
            SetTextColor(hDC, 0);
            if (GetWindowLongA((HWND)lParam, GWL_ID) == 18011) {
                font = Main::hFont;
            } else {
                font = Main::hSmallFont;
            }
            SelectObject(hDC, font);
            SetBkMode(hDC, TRANSPARENT);
        }

    epitaph_dialog_brush_result:
        result = (BOOL)Main::hBackBrush;
        break;

    default:
        result = 0;
        break;
    }

    return result;
}

#pragma optimize("", on)
