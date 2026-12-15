#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "../audio/playback.h"
#include "../app/main.h"
#include "../app/gendlg.h"
#include "../app/window_rect.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "landmark.h"
#include "../graphics/dialog_bitmap_ids.h"

#pragma intrinsic(memset)
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

struct TalkDlgInfo {
    DIBObj playUp, playDown, stopUp, stopDown;
    DIBObj okUp, okDown, balloon, figure;
    long which;
};

typedef char TalkDlgInfoLayout[
    sizeof(TalkDlgInfo) == 324 && offsetof(TalkDlgInfo, balloon) == 240 &&
    offsetof(TalkDlgInfo, figure) == 280 && offsetof(TalkDlgInfo, which) == 320 ? 1 : -1];

#define kTalkClose 300
#define kTalkPlay 306
#define kTalkStop 307
#define kTalkDescription 4720

#pragma optimize("s", off)
#pragma optimize("t", on)

// TRVDLG.CPP (Win16 21:3b3d).
BOOL CALLBACK TalkDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    HDC hDC;
    // The title, description and wave filename share this buffer.
    char text[500];
    PAINTSTRUCT ps;
    RECT parentRect;
    POINT centerPt;
    RECT dlgRect;
    RECT newRect;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return FALSE;

    case WM_INITDIALOG: {
        unsigned int dlgXUnit;
        unsigned int dlgYUnit;
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        if (GetLastDlgLoc("Talk Dialog", &newRect) == 0) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = CenterX(parentRect);
            centerPt.y = CenterY(parentRect);
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(hDlg, 0, centerPt.x + (dlgRect.left - dlgRect.right) / 2,
                         centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
                         Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
        } else {
            SetWindowPos(hDlg, 0, newRect.left, newRect.top, Width(dlgRect),
                         Height(dlgRect), SWP_NOZORDER);
        }

        if (Main::cdROMversion != 0) {
            MapDlgControl(hDlg, kTalkPlay, dlgXUnit, dlgYUnit);
            MapDlgControl(hDlg, kTalkStop, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, kTalkDescription, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kTalkClose, dlgXUnit, dlgYUnit);

        TalkDlgInfo* dlgInfo = new TalkDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC,
                        "TalkDlgProc", 0);
            PostQuitMessage(0);
            return 0;
        }

        memset(dlgInfo, 0, sizeof(*dlgInfo));
        dlgInfo->balloon.LoadRes(Main::hSuppInst, 4722);
        dlgInfo->figure.LoadRes(Main::hSuppInst, 4721);
        // Each stop has three speakers. Their title, description and wave file
        // occupy consecutive entries in a block of 16 string resources.
        const int which = (short)lParam;
        dlgInfo->figure.LoadDIB(Main::hSuppInst, CLandmark::landmark->talkerbmp[which], 0, 0, 0, 0);
        dlgInfo->which = lParam;

        LoadStringA(Main::hSuppInst,
                    CLandmark::landmark->landmarkID * cStringsPerGroup + which * 3 + 0xd2,
                    text, sizeof(text));
        SetWindowTextA(hDlg, text);

        memset(text, 0, sizeof(text));
        LoadStringA(Main::hSuppInst,
                    CLandmark::landmark->landmarkID * cStringsPerGroup + which * 3 + 0xd3,
                    text, sizeof(text));
        SetWindowTextA(GetDlgItem(hDlg, kTalkDescription), text);

        if (Main::cdROMversion != 0) {
            dlgInfo->playUp.LoadRes(Main::hInstance, kPlayUp);
            dlgInfo->playDown.LoadRes(Main::hInstance, kPlayDown);
            dlgInfo->stopUp.LoadRes(Main::hInstance, kStopUp);
            dlgInfo->stopDown.LoadRes(Main::hInstance, kStopDown);
            ResizeControl(hDlg, kTalkPlay, dlgInfo->playUp.width, dlgInfo->playUp.height);
            ResizeControl(hDlg, kTalkStop, dlgInfo->stopUp.width, dlgInfo->stopUp.height);
        }

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        ResizeControl(hDlg, kTalkClose, dlgInfo->okUp.width, dlgInfo->okUp.height);

        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        SetFocus(GetDlgItem(hDlg, kTalkClose));
        SendMessageA(hDlg, DM_SETDEFID, kTalkClose, 0);
        return 0;
    }

    case WM_DESTROY: {
        TalkDlgInfo* dlgInfo = (TalkDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Talk Dialog", &dlgRect);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_ERASEBKGND: {
        RECT rect;
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        return 1;
    }

    case WM_CTLCOLORSTATIC: {
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (LONG)Main::hBackBrush;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        TalkDlgInfo* dlgInfo = (TalkDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dlgInfo->figure.Display(hDC);
        dlgInfo->balloon.Display(hDC);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        TalkDlgInfo* dlgInfo = (TalkDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kTalkClose:
                dlgInfo->okUp.Display(dis->hDC);
                return 1;
            case kTalkPlay:
                dlgInfo->playUp.Display(dis->hDC);
                return 1;
            case kTalkStop:
                dlgInfo->stopUp.Display(dis->hDC);
                return 1;
            default:
                return 1;
            }

        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kTalkClose:
                    dlgInfo->okDown.Display(dis->hDC);
                    return 1;
                case kTalkPlay:
                    dlgInfo->playDown.Display(dis->hDC);
                    return 1;
                case kTalkStop:
                    dlgInfo->stopDown.Display(dis->hDC);
                    return 1;
                default:
                    return 1;
                }
            }

            switch (wParam) {
            case kTalkClose:
                dlgInfo->okUp.Display(dis->hDC);
                return 1;
            case kTalkPlay:
                dlgInfo->playUp.Display(dis->hDC);
                return 1;
            case kTalkStop:
                dlgInfo->stopUp.Display(dis->hDC);
                return 1;
            default:
                return 1;
            }

        default:
            return 1;
        }
    }

    case WM_COMMAND: {
        unsigned short command;
        TalkDlgInfo* dlgInfo = (TalkDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        command = LOWORD(wParam);
        switch (command) {
        case kTalkClose:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                CloseMCI();
            }
            EndDialog(hDlg, 1);
            break;

        case kTalkPlay:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                memset(text, 0, 20);
                LoadStringA(Main::hSuppInst, CLandmark::landmark->GetTalkerWaveID((short)dlgInfo->which),
                            text, 19);
                OpenMCI(Main::hNonModalDlg, text);
                PlayMCI();
            }
            break;

        case kTalkStop:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                StopMCI();
            }
            break;
        }
        return 1;
    }
    }
    return FALSE;
}

#pragma optimize("", on)
