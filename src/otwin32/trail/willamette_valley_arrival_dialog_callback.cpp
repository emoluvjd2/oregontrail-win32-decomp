#include <windows.h>
#include "../audio/playback.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/otctrl.h"
#include "../app/main.h"
#include "../app/application_messages.h"

void MapDlgControl(HWND hParent, int childID, int dlgXUnit, int dlgYUnit);
void ResizeControl(HWND hDlg, int childID, int width, int height);
int SelectDialogCursor(int busy, HWND hDlg);

#pragma pack(push, 1)
struct ArrivalDialogBitmaps {
    DIBObj continue_up;
    DIBObj continue_down;
    DIBObj arrival_background;
};
#pragma pack(pop)

typedef char OtWillametteArrivalInlineStateSizeMustBe78
    [sizeof(ArrivalDialogBitmaps) == 0x78 ? 1 : -1];

enum ArrivalResource {
    ID_CONTINUE = 300,
    ID_BITMAP_CONTINUE_UP = 0x2826,
    ID_BITMAP_CONTINUE_DOWN = 0x2827,
    ID_BITMAP_ARRIVAL = 0x445c,
    ID_RECT_ARRIVAL = 0x445d
};

#pragma optimize("t", on)
#pragma optimize("w", on)

// Play the arrival theme only when music is enabled. The CD edition
// uses land18.wav and the other edition uses land18.mid.
static __inline void StartArrivalMusic(HWND dialog) {
    if (Main::musicOn != 0) {
        if (Main::cdROMversion != 0) {
            OpenMCI(dialog,
                                                 "land18.wav");
            PlayMCI();
        } else {
            OpenMidi(
                dialog, "land18.mid");
            PlayMidi(0);
        }
    }
}

static __inline void StopArrivalMusic() {
    if (Main::cdROMversion != 0) {
        StopMCI();
    } else {
        StopMidi();
    }
}

static __inline void CloseArrivalMusic() {
    if (Main::cdROMversion != 0) {
        CloseMCI();
    } else {
        CloseMidi();
    }
}

// WILLVALL.CPP (Win16 31:0000).
int __stdcall WillVallDlgProc(
    HWND hDlg,
    unsigned int iMsg,
    unsigned int wParam,
    long lParam)
{
    ArrivalDialogBitmaps* state;
    RECT dialog_rect;
    switch (iMsg) {
    case WM_DESTROY: {
        state = (ArrivalDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
        if (state != 0) {
            delete state;
        }
        if (Main::musicOn != 0) {
            CloseArrivalMusic();
        }
    }
        return 1;

    case WM_PAINT: {
        RaisedPanel panel;
        PAINTSTRUCT paint;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        HCURSOR(WINAPI * load_cursor)(HINSTANCE, LPCSTR) = LoadCursorA;
        HDC dc = BeginPaint(hDlg, &paint);
        SelectPalette(dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(dc);
        SelectObject(dc, Main::hFont);
        state = (ArrivalDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
        state->arrival_background.Display(dc);
        panel.LoadRes(
            Main::hInstance,
            MAKEINTRESOURCE(ID_RECT_ARRIVAL));
        FillRect(dc, &panel.rect, Main::hBackBrush);
        panel.Display(dc);
        EndPaint(hDlg, &paint);
        Main::working = 0;
        SetFocus(GetDlgItem(hDlg, ID_CONTINUE));
        SendMessageA(hDlg, DM_SETDEFID, ID_CONTINUE, 0);
        SetCursor(load_cursor(0, IDC_ARROW));
    }
        return 1;

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* draw = (LPDRAWITEMSTRUCT)lParam;

        state = (ArrivalDialogBitmaps*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(draw->hDC, Main::hPal, 0);
        RealizePalette(draw->hDC);

        switch (draw->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case ID_CONTINUE:
                state->continue_up.Display(draw->hDC);
                break;
            }
            break;

        case ODA_SELECT:
            if ((draw->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case ID_CONTINUE:
                    state->continue_down.Display(draw->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case ID_CONTINUE:
                    state->continue_up.Display(draw->hDC);
                    break;
                }
            }
            break;

        default:
            break;
        }
        return 1;
    }

    case WM_INITDIALOG: {
        unsigned int horizontal_base_units;
        unsigned int vertical_base_units;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        GetClientRect(GetParent(hDlg), &dialog_rect);
        horizontal_base_units = LOWORD(GetDialogBaseUnits());
        vertical_base_units = HIWORD(GetDialogBaseUnits());
        POINT origin;
        origin.x = dialog_rect.left + 10;
        origin.y = dialog_rect.top + 10;
        SetWindowPos(hDlg, 0, origin.x, origin.y,
                     dialog_rect.right - dialog_rect.left - 20,
                     dialog_rect.bottom - dialog_rect.top - 20, SWP_NOZORDER);
        GetClientRect(hDlg, &dialog_rect);
        MapDlgControl(
            hDlg, ID_CONTINUE, horizontal_base_units, vertical_base_units);

        StartArrivalMusic(hDlg);

        state = new ArrivalDialogBitmaps;
        if (state == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WillVallDlgProc", MB_OK);
            PostQuitMessage(0);
            return 0;
        }

        state->continue_up.LoadRes(Main::hInstance, ID_BITMAP_CONTINUE_UP);
        state->continue_down.LoadRes(Main::hInstance, ID_BITMAP_CONTINUE_DOWN);
        state->arrival_background.LoadRes(Main::hInstance, ID_BITMAP_ARRIVAL);
        ResizeControl(hDlg, ID_CONTINUE, state->continue_up.width,
                                state->continue_up.height);
        SetWindowLongA(hDlg, DWL_USER, (LONG)state);
        SetFocus(GetDlgItem(hDlg, ID_CONTINUE));
        SendMessageA(hDlg, DM_SETDEFID, ID_CONTINUE, 0);
    }
        return 0;

    case WM_COMMAND:
        if (static_cast<short>(LOWORD(wParam)) == ID_CONTINUE) {
            PostMessageA(GetParent(hDlg), OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            DestroyWindow(hDlg);
        }
        return 1;

    case WM_CTLCOLORDLG: {
        HDC dc = (HDC)wParam;
        SelectPalette(dc, Main::hPal, 0);
        RealizePalette(dc);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, 0);
        SelectObject(dc, Main::hFont);
        return (LONG)Main::hBackBrush;
    }

    case WM_USER + 0x65: // Pause game audio.
        StopArrivalMusic();
        return 1;

    case WM_USER + 0x6b: // Release game audio.
        CloseArrivalMusic();
        return 1;
    }

    return 0;
}

#pragma optimize("", on)
