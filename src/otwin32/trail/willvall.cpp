#define WIN32_LEAN_AND_MEAN
#include <stdlib.h>
#include <windows.h>
#include "../app/window_rect.h"
#include "../audio/playback.h"
#include "../graphics/otctrl.h"
#include <mmsystem.h>
#include "../app/main.h"
#include "../app/application_messages.h"
#include "../app/gendlg.h"
#include "../app/oregon.h"
#include "../graphics/dialog_bitmap_ids.h"

struct WillVallDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj backDIB;
};

enum { kValleyBackground = 0x445c, kValleyPanel = 0x445d };

// Play the arrival theme only when music is enabled. The CD edition
// uses land18.wav and the other edition uses land18.mid.
static inline void StartArrivalMusic(HWND dialog)
{
    if (Main::musicOn != 0) {
        if (Main::cdROMversion != 0) {
            OpenMCI(dialog, "land18.wav");
            PlayMCI();
        } else {
            OpenMidi(dialog, "land18.mid");
            PlayMidi(0);
        }
    }
}

static inline void StopArrivalMusic()
{
    if (Main::cdROMversion != 0) {
        StopMCI();
    } else {
        StopMidi();
    }
}

static inline void CloseArrivalMusic()
{
    if (Main::cdROMversion != 0) {
        CloseMCI();
    } else {
        CloseMidi();
    }
}

// The main window opens the score dialog after the player dismisses
// the arrival picture. The CD recording and MIDI share the same controls.
BOOL CALLBACK WillVallDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    WillVallDlgInfo* dlgInfo;
    RECT parentRect;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo = (WillVallDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        if (Main::musicOn != 0) {
            CloseArrivalMusic();
        }
        return 1;
    }

    case WM_PAINT: {
        RaisedPanel panel;
        PAINTSTRUCT paint;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        HDC dc = BeginPaint(hDlg, &paint);
        SelectPalette(dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(dc);
        SelectObject(dc, Main::hFont);
        dlgInfo = (WillVallDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(dc);
        panel.LoadRes(Main::hInstance, MAKEINTRESOURCE(kValleyPanel));
        FillRect(dc, &panel.rect, Main::hBackBrush);
        panel.Display(dc);
        EndPaint(hDlg, &paint);
        Main::working = 0;
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* draw = (LPDRAWITEMSTRUCT)lParam;

        dlgInfo = (WillVallDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(draw->hDC, Main::hPal, 0);
        RealizePalette(draw->hDC);

        switch (draw->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(draw->hDC);
                break;
            }
            break;

        case ODA_SELECT:
            if ((draw->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(draw->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(draw->hDC);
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
        unsigned int dlgXUnit;
        unsigned int dlgYUnit;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        GetClientRect(GetParent(hDlg), &parentRect);
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        POINT pt;
        const int dialogInset = 10;
        pt.x = parentRect.left + dialogInset;
        pt.y = parentRect.top + dialogInset;
        SetWindowPos(hDlg, 0, pt.x, pt.y,
                     Width(parentRect) - 2 * dialogInset,
                     Height(parentRect) - 2 * dialogInset, SWP_NOZORDER);
        GetClientRect(hDlg, &parentRect);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        StartArrivalMusic(hDlg);

        dlgInfo = new WillVallDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WillVallDlgProc", MB_OK);
            PostQuitMessage(0);
            return 0;
        }

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->backDIB.LoadRes(Main::hInstance, kValleyBackground);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width,
                      dlgInfo->okUp.height);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        return 0;
    }

    case WM_COMMAND:
        if (static_cast<short>(LOWORD(wParam)) == BTN_OK) {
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

    case OTM_PAUSE_AUDIO: // Pause game audio.
        StopArrivalMusic();
        return 1;

    case OTM_CLOSE_AUDIO: // Release game audio.
        CloseArrivalMusic();
        return 1;
    }

    return 0;
}
