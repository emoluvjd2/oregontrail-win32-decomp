#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#define STRICT
#include "../app/oregon.h"
#include "../app/application_messages.h"
#include "../app/main.h"
#include "epitaph_dialog_callback.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../app/gendlg.h"
#include "../audio/playback.h"

const int kEpitaphDlg = 222;
const int kEpitaphPrompt = 18000;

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

// DEATH.CPP (Win16 30:0000).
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
