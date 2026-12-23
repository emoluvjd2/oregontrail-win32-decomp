#define WIN32_LEAN_AND_MEAN
#define STRICT
#include <windows.h>
#include "../app/main.h"
#include <mmsystem.h>
#include "hunting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../app/application_messages.h"
#include "../app/oregon.h"

enum {
    kMenuOpen = WM_USER + 100,
    kAppInactive = WM_USER + 101,
    kMenuClose = WM_USER + 102,
    kAppActive = WM_USER + 103
};

enum {
    kHuntCursor = 0x20,
    kArrowCursor = 0x40
};

enum {
    kHuntRight = HUNT_BACK_X + HUNT_BACK_WIDTH - 1,
    kHuntBottom = HUNT_BACK_Y + HUNT_BACK_HEIGHT - 1
};

static inline void RedrawSprites(Hunt* hunting)
{
    for (int i = 0; i < max_objects; ++i) {
        hunting->RefreshObjects(hunting->huntDC, i);
    }
}

// Keep the dialog and animation loop in sync when a menu opens, focus
// changes, or the player moves to a new scene.
BOOL CALLBACK HuntDlgProc(HWND hDlg, UINT iMessage, WPARAM wParam, LPARAM lParam)
{
    Hunt* hunting;
    RECT rect;

    switch (iMessage) {
    case WM_DESTROY:
        // The main window clears the active dialog after DestroyWindow returns.
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        timeEndPeriod(HUNT_TIMER_RESOLUTION);
        ReleaseDC(hDlg, (HDC)hunting->huntDC);
        delete hunting;
        return 1;

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        ReleaseDC(hDlg, (HDC)hunting->huntDC);
        PaintHuntDlg(hDlg);
        hunting->huntDC = GetDC(hDlg);
        SelectPalette((HDC)hunting->huntDC, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette((HDC)hunting->huntDC);
        RedrawSprites(hunting);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND: {
        SelectPalette((HDC)wParam, static_cast<HPALETTE>(Main::hPal), 0);
        GetClientRect(hDlg, &rect);
        FillRect((HDC)wParam, &rect, static_cast<HBRUSH>(Main::hBackBrush));
        return 1;
    }

    case WM_SETCURSOR:
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        if (hunting->hit == kHuntCursor) {
            SetCursor((HCURSOR)hunting->gun_sight);
        } else if (hunting->hit == kArrowCursor) {
            SetCursor((HCURSOR)hunting->arrow);
        } else {
            DefWindowProcA(hDlg, iMessage, wParam, lParam);
        }
        return 1;

    case WM_DRAWITEM: {
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        SelectPalette(dis->hDC, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == HUNT_MOVE_ID) {
                hunting->moveBtnUp.Display(dis->hDC);
            } else {
                hunting->stopBtnUp.Display(dis->hDC);
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == HUNT_MOVE_ID) {
                    hunting->moveBtnDown.Display(dis->hDC);
                } else {
                    hunting->stopBtnDown.Display(dis->hDC);
                }
            } else {
                if (wParam == HUNT_MOVE_ID) {
                    hunting->moveBtnUp.Display(dis->hDC);
                } else {
                    hunting->stopBtnUp.Display(dis->hDC);
                }
            }
            break;
        }
        return 1;
    }

    case WM_NCHITTEST: {
        long retval = DefWindowProcA(hDlg, iMessage, wParam, lParam);
        if (retval == HTCLIENT) {
            hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
            hunting->hit = 1;
            if (hunting->start_animation == 1) {
                POINT pt;
                pt.x = LOWORD(lParam);
                pt.y = HIWORD(lParam);
                ScreenToClient(hDlg, &pt);
                if (pt.x > HUNT_BACK_X && pt.x < kHuntRight && pt.y > HUNT_BACK_Y && pt.y < kHuntBottom) {
                    hunting->hit = kHuntCursor;
                } else {
                    hunting->hit = kArrowCursor;
                }
            } else {
                hunting->hit = kArrowCursor;
            }
        } else {
            // Both originals skip the state lookup on a nonclient hit.
            // This write through an unset pointer is a historical defect.
            hunting->hit = 0;
        }
        return 0;
    }

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitHuntDlg(hDlg);
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        return 0;

    case WM_COMMAND:
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case HUNT_MOVE_ID: { // Next scene
            ++hunting->background_frame;
            if (hunting->background_frame > 2) {
                hunting->background_frame = 0;
            }

            if (hunting->background != 0) {
                delete hunting->background;
            }
            hunting->background = new Image(
                static_cast<HINSTANCE>(Main::hSuppInst),
                HUNT_BACK_WIDTH,
                HUNT_BACK_HEIGHT,
                (LPCSTR)(hunting->hunt_background + hunting->background_frame));
            hunting->background->DrawImage(hunting->huntDC, HUNT_BACK_X, HUNT_BACK_Y);
            for (int slot = 0; slot < max_objects; ++slot) {
                hunting->object[slot]->status = hunt_unused;
            }
            hunting->scare_timer = 0;
            break;
        }
        case HUNT_STOP_ID: // Finish
            hunting->hunt_done = 1;
            break;
        }
        return 1;

    case WM_CTLCOLORDLG:
        SelectPalette((HDC)wParam, static_cast<HPALETTE>(Main::hPal), 0);
        RealizePalette((HDC)wParam);
        return (int)Main::hBackBrush;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        hunting->bullet_end_x = LOWORD(lParam);
        hunting->bullet_end_y = HIWORD(lParam);
        hunting->FireGun();
        return 1;

    case kMenuOpen:
    case kAppInactive:
        sndPlaySoundA(0, 0);
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        hunting->animate = 0;
        return 1;

    case kMenuClose:
    case kAppActive:
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        hunting->animate = 1;
        return 1;

    case OTM_START_HUNT:
        hunting = (Hunt*)GetWindowLongA(hDlg, DWL_USER);
        if (hunting->HuntMessageLoop(Main::hNonModalDlg) == 1) {
            HuntResultsInfo* hr = new HuntResultsInfo;
            hr->bulletsUsed = hunting->bullets_used;
            hr->poundsShot = hunting->food_shot;
            SendMessageA(GetParent(hDlg), OTM_HUNT_RESULTS, 0, (LPARAM)hr);
            PostMessageA(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            delete hr;
        }
        return 1;
    }

    return 0;
}
