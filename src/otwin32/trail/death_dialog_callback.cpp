#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#define STRICT
#include "../app/main.h"
#include "epitaph_dialog_callback.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"

#pragma pack(push, 1)
// Each open death dialog owns its background and three button pairs.
struct DeathDialogBitmaps {
    DIBObj epitaph_up;
    DIBObj epitaph_down;
    DIBObj alternate_up;
    DIBObj alternate_down;
    DIBObj continue_up;
    DIBObj continue_down;
    DIBObj death_background;

    void DrawButton(
        DIBObj& bitmap, HDC dc)
    {
        bitmap.Display(dc);
    }
};
#pragma pack(pop)

typedef char OtDeathIntWidthMustBe4[sizeof(int) == 4 ? 1 : -1];
typedef char OtDeathLongWidthMustBe4[sizeof(long) == 4 ? 1 : -1];
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#include "../app/gendlg.h"
#include "../audio/playback.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// DEATH.CPP (Win16 30:0000).
BOOL CALLBACK DeathDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT paint;
    RECT paint_rect;
    RECT parent_rect;
    HDC dc;
    DeathDialogBitmaps* state;
    unsigned int command;

    int dlgXUnit, dlgYUnit;
    switch (iMsg) {
    case WM_DESTROY:
        state = (DeathDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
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
        state = (DeathDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
        dc = BeginPaint(hDlg, &paint);
        SelectPalette(dc, static_cast<HPALETTE>(Main::hPal), 0);
        UnrealizeObject(static_cast<HPALETTE>(Main::hPal));
        RealizePalette(dc);
        SelectObject(dc, Main::hFont);
        GetClientRect(hDlg, &paint_rect);
        FillRect(dc, &paint_rect, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        state->DrawButton(state->death_background, dc);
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
        DeathDialogBitmaps* buttons;
        DRAWITEMSTRUCT* draw = (LPDRAWITEMSTRUCT)lParam;

        buttons =
            (DeathDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(draw->hDC, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette(draw->hDC);

        switch (draw->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case 0x012c:
                buttons->DrawButton(buttons->continue_up, draw->hDC);
                break;
            case 0x0134:
                buttons->DrawButton(buttons->epitaph_up, draw->hDC);
                break;
            case 0x0135:
                buttons->DrawButton(buttons->alternate_up, draw->hDC);
                break;
            }
            break;

        case ODA_SELECT:
            if ((draw->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case 0x012c:
                    buttons->DrawButton(buttons->continue_down, draw->hDC);
                    break;
                case 0x0134:
                    buttons->DrawButton(buttons->epitaph_down, draw->hDC);
                    break;
                case 0x0135:
                    buttons->DrawButton(buttons->alternate_down, draw->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case 0x012c:
                    buttons->DrawButton(buttons->continue_up, draw->hDC);
                    break;
                case 0x0134:
                    buttons->DrawButton(buttons->epitaph_up, draw->hDC);
                    break;
                case 0x0135:
                    buttons->DrawButton(buttons->alternate_up, draw->hDC);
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
                4);
        }
        MapDlgControl(
            hDlg, 0x4652, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 0x4653, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 18000, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 0x0134, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 0x0135, dlgXUnit, dlgYUnit);
        MapDlgControl(
            hDlg, 300, dlgXUnit, dlgYUnit);

        if (lParam == 7 && Main::enableEpitaphs != 0) {
            ShowWindow(GetDlgItem(hDlg, 18000), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, 0x0134), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, 0x0135), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, 300), SW_HIDE);
        } else {
            ShowWindow(GetDlgItem(hDlg, 18000), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, 0x0134), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, 0x0135), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, 300), SW_SHOW);
            SetFocus(GetDlgItem(hDlg, 300));
            SendMessageA(hDlg, DM_SETDEFID, 300, 0);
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

        state = new DeathDialogBitmaps;
        if (state == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "DeathDlgProc", MB_OK);
            PostQuitMessage(0);
        } else {
            state->epitaph_up.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x284d);
            state->epitaph_down.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x284e);
            state->alternate_up.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x284f);
            state->alternate_down.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x2850);
            state->continue_up.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x2851);
            state->continue_down.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x2852);
            state->death_background.LoadRes(
                    static_cast<HINSTANCE>(Main::hInstance),
                    0x4651);
            state->death_background.LoadDIB(
                    static_cast<HINSTANCE>(Main::hInstance),
                    static_cast<unsigned short>(0x3cd6),
                    0,
                    0,
                    0,
                    0);
            ResizeControl(
                hDlg,
                300,
                state->continue_up.width,
                state->continue_up.height);
            ResizeControl(
                hDlg,
                0x0135,
                state->alternate_up.width,
                state->alternate_up.height);
            ResizeControl(
                hDlg,
                0x0134,
                state->epitaph_up.width,
                state->epitaph_up.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)state);
        }
        break;

    case WM_COMMAND:
        command = wParam & 0xffff;
        switch (command) {
        case 0x0134:
            if (Main::musicOn != 0) {
                if (Main::cdROMversion != 0) {
                    CloseMCI();
                } else {
                    CloseMidi();
                }
            }
            DialogBoxParamA(
                static_cast<HINSTANCE>(Main::hInstance),
                MAKEINTRESOURCE(222),
                hDlg,
                EpitaphDlgProc,
                0);
            break;

        case 300:
        case 0x0135:
            break;

        default:
            return 1;
        }
        PostMessageA(GetParent(hDlg), 0x046d /* OTM_SHOW_TITLE */, 0, 0);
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
        SetTextColor(dc, 0x00ffffff);
        return (BOOL)GetStockObject(BLACK_BRUSH);

    case 0x0465:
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

#pragma optimize("", on)
