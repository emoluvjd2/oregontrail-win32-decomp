// DEATH.CPP. Show the outcome and offer the party leader an epitaph.
#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#define STRICT
#include "../app/oregon.h"
#include "../app/application_messages.h"
#include "../app/main.h"
#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../app/gendlg.h"
#include "../audio/playback.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "graves.h"
#include <string.h>

BOOL CALLBACK EpitaphDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

const int kEpitaphDlg = 222;
const int kEpitaphPrompt = 18000;
const int kEpitaphCaption = 18011, kEpitaphText = 18013;

// The death dialog uses its own set of Yes, No and OK bitmaps.
#define kDeathYesUp            10317
#define kDeathYesDown          10318
#define kDeathNoUp             10319
#define kDeathNoDown           10320
#define kDeathOKUp             10321
#define kDeathOKDown           10322
#define kDeathImagePlacement   18001
#define kDeathBackgroundDIB    15574

// Each open death dialog owns its background and three button pairs.
struct DeathDlgInfo {
    DIBObj yesUp;
    DIBObj yesDown;
    DIBObj noUp;
    DIBObj noDown;
    DIBObj okUp;
    DIBObj okDown;
    DIBObj deathImage;

    void DrawButton(DIBObj& bitmap, HDC dc)
    {
        bitmap.Display(dc);
    }
};

// Each open epitaph dialog owns both states of the OK and Cancel buttons.
struct EpitaphDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj cancelUp;
    DIBObj cancelDown;
};

// When travel ends in a death, offer to save an epitaph before returning
// to the title. A death during rafting skips the editor.
BOOL CALLBACK DeathDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT paint;
    RECT paint_rect;
    RECT parent_rect;
    HDC dc;
    DeathDlgInfo* state;
    unsigned int command;

    int dlgXUnit, dlgYUnit;
    switch (iMsg) {
    case WM_DESTROY:
        state = (DeathDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (state != 0) {
            delete state;
        }
        if (Main::musicOn != 0) {
            if (Main::cdROMversion != 0) {
                CloseMCI();
            } else {
                CloseMidi();
            }
        }
        return 1;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        state = (DeathDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dc = BeginPaint(hDlg, &paint);
        SelectPalette(dc, static_cast<HPALETTE>(Main::hPal), 0);
        UnrealizeObject(static_cast<HPALETTE>(Main::hPal));
        RealizePalette(dc);
        SelectObject(dc, Main::hFont);
        GetClientRect(hDlg, &paint_rect);
        FillRect(dc, &paint_rect, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        state->DrawButton(state->deathImage, dc);
        EndPaint(hDlg, &paint);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_DRAWITEM: {
        DeathDlgInfo* buttons;
        DRAWITEMSTRUCT* draw = (LPDRAWITEMSTRUCT)lParam;

        buttons =
            (DeathDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(draw->hDC, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette(draw->hDC);

        // Windows sends ODA_SELECT for both a press and a release.
        switch (draw->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                buttons->DrawButton(buttons->okUp, draw->hDC);
                break;
            case BTN_YES:
                buttons->DrawButton(buttons->yesUp, draw->hDC);
                break;
            case BTN_NO:
                buttons->DrawButton(buttons->noUp, draw->hDC);
                break;
            }
            break;

        case ODA_SELECT:
            if ((draw->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_OK:
                    buttons->DrawButton(buttons->okDown, draw->hDC);
                    break;
                case BTN_YES:
                    buttons->DrawButton(buttons->yesDown, draw->hDC);
                    break;
                case BTN_NO:
                    buttons->DrawButton(buttons->noDown, draw->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_OK:
                    buttons->DrawButton(buttons->okUp, draw->hDC);
                    break;
                case BTN_YES:
                    buttons->DrawButton(buttons->yesUp, draw->hDC);
                    break;
                case BTN_NO:
                    buttons->DrawButton(buttons->noUp, draw->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        GetClientRect(GetParent(hDlg), &parent_rect);
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        {
            int window_y = parent_rect.top + 10;
            int window_x = parent_rect.left + 10;
            SetWindowPos(
                hDlg,
                0,
                window_x,
                window_y,
                parent_rect.right - parent_rect.left - 20,
                parent_rect.bottom - parent_rect.top - 20,
                SWP_NOZORDER);
        }
        MapDlgControl(
            hDlg, 18002, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 18003, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, kEpitaphPrompt, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, BTN_YES, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, BTN_NO, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // Only the travel state can offer an epitaph. The rafting
        // minigame shows just OK, even when epitaphs are enabled.
        if (lParam == 7 && Main::enableEpitaphs != 0) {
            ShowWindow(GetDlgItem(hDlg, kEpitaphPrompt), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_HIDE);
        } else {
            ShowWindow(GetDlgItem(hDlg, kEpitaphPrompt), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_YES), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_NO), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, BTN_OK), SW_SHOW);
            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        }

        if (Main::musicOn != 0) {
            if (Main::cdROMversion != 0) {
                OpenMCI(
                    hDlg,
                    "deathsng.wav");
                PlayMCI();
            } else {
                OpenMidi(
                    hDlg,
                    "bury.mid");
                PlayMidi(0);
            }
        }

        state = new DeathDlgInfo;
        if (state == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "DeathDlgProc", MB_OK);
            PostQuitMessage(0);
        } else {
            state->yesUp.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathYesUp);
            state->yesDown.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathYesDown);
            state->noUp.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathNoUp);
            state->noDown.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathNoDown);
            state->okUp.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathOKUp);
            state->okDown.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathOKDown);
            // The placement record and the background pixels are separate resources.
            state->deathImage.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    kDeathImagePlacement);
            state->deathImage.LoadDIB(
                    static_cast<HINSTANCE>(Main::hInstance),
                    static_cast<unsigned short>(kDeathBackgroundDIB),
                    0,
                    0,
                    0,
                    0);
            ResizeControl(
                hDlg,
                BTN_OK,
                state->okUp.width,
                state->okUp.height);
            ResizeControl(
                hDlg,
                BTN_NO,
                state->noUp.width,
                state->noUp.height);
            ResizeControl(
                hDlg,
                BTN_YES,
                state->yesUp.width,
                state->yesUp.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)state);
        }
        break;

    case WM_COMMAND:
        command = wParam & 0xffff;
        // All three choices return to the title. Yes first opens the editor.
        switch (command) {
        case BTN_YES:
            if (Main::musicOn != 0) {
                if (Main::cdROMversion != 0) {
                    CloseMCI();
                } else {
                    CloseMidi();
                }
            }
            DialogBoxParamA(
                static_cast<HINSTANCE>(Main::hInstance),
                MAKEINTRESOURCE(kEpitaphDlg),
                hDlg,
                EpitaphDlgProc,
                0);
            break;

        case BTN_OK:
        case BTN_NO:
            break;

        default:
            return 1;
        }
        PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
        EndDialog(hDlg, 0);
        return 1;

    case WM_CTLCOLORDLG:
        dc = (HDC)wParam;
        SelectPalette(dc, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette(dc);
        return (BOOL)GetStockObject(BLACK_BRUSH);

    case WM_CTLCOLORSTATIC:
        dc = (HDC)wParam;
        SelectPalette(dc, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette(dc);
        SelectObject(dc, Main::hFont);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        return (BOOL)GetStockObject(BLACK_BRUSH);

    case OTM_PAUSE_AUDIO:
        if (Main::musicOn != 0) {
            if (Main::cdROMversion != 0) {
                StopMCI();
            } else {
                StopMidi();
            }
        }
        break;
    }

    return 0;
}

// Collect the epitaph for the party leader. OK saves the grave and
// Cancel discards the edit. Both buttons close the dialog with result zero.
BOOL CALLBACK EpitaphDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    char text[maxepitaph];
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
            prefixCapacity = maxepitaph - 1 - (int)strlen(CUserGame::usergame->GetName(0));
            GetWindowTextA(GetDlgItem(hDlg, kEpitaphCaption), text, prefixCapacity);
            strcat(text, CUserGame::usergame->GetName(0));
            SetWindowTextA(GetDlgItem(hDlg, kEpitaphCaption), text);
            memset(text, 0, sizeof(text));

            MapDlgControl(hDlg, 18010, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, kEpitaphCaption, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, kEpitaphText, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

            PostMessageA(GetDlgItem(hDlg, kEpitaphText), EM_LIMITTEXT, maxepitaph - 1, 0);
            PostMessageA(GetDlgItem(hDlg, kEpitaphText), WM_SETFONT, (WPARAM)Main::hFont, 0);
            SetFocus(GetDlgItem(hDlg, kEpitaphText));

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

            ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
            ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
            SetFocus(GetDlgItem(hDlg, kEpitaphText));
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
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
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;

                case BTN_CANCEL:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;

                default:
                    break;
                }
                break;

            case ODA_SELECT:
                if ((dis->itemState & ODS_SELECTED) != 0) {
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okDown.Display(dis->hDC);
                        break;

                    case BTN_CANCEL:
                        dlgInfo->cancelDown.Display(dis->hDC);
                        break;

                    default:
                        break;
                    }
                } else {
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okUp.Display(dis->hDC);
                        break;

                    case BTN_CANCEL:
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

            if (id != BTN_OK) {
                if (id != BTN_CANCEL) {
                    result = 1;
                    break;
                }
            } else {
                char* textPtr;

                GetWindowTextA(GetDlgItem(hDlg, kEpitaphText), text, sizeof(text));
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
            if (GetWindowLongA((HWND)lParam, GWL_ID) == kEpitaphCaption) {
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
