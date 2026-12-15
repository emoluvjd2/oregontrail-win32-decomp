// Guide Book navigation, narration, and page index dialogs.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This Product recovery source requires 32-bit Visual C++."
#endif

#include "../app/gendlg.h"
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "../graphics/dialog_bitmap_ids.h"
#include <mmsystem.h>
#include "../audio/playback.h"
#include "../app/main.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"

#pragma intrinsic(memset, strcpy, strcat, strlen)

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")

#pragma pack(push, 1)

#include "gb.h"
#pragma pack(pop)

typedef char OtGuideDrawItemSizeMustBe30[
    sizeof(DRAWITEMSTRUCT) == 0x30 ? 1 : -1];
typedef char OtGuideBitmapSizeMustBe28[
    sizeof(DIBObj) == 0x28 ? 1 : -1];
typedef char OtGuideDialogStateSizeMustBe1e0[
    sizeof(GuideDlgInfo) == 0x1e0 ? 1 : -1];
typedef char OtGuideIndexStateSizeMustBeA0[
    sizeof(GuideIndexDlgInfo) == 0xa0 ? 1 : -1];

static int current_item;

#define kMenuOpen 0x464
#define kGuideBookCancel 0x12d
#define kGuideBookClose 0x12c
#define kGuideBookPlay 0x132
#define kGuideBookStop 0x133

static inline void LoadGuideButton(
    DIBObj& button, short descriptor)
{
    button.LoadRes(Main::hInstance, descriptor);
}

static __inline void DrawGuideButton(
    DIBObj* bitmap, HDC hDC)
{
    bitmap->Display(hDC);
}

void InitGuideBookPage(HWND hDlg, int page);
BOOL CALLBACK GuideIndexDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

#pragma optimize("s", off)
#pragma optimize("t", on)

// GB.CPP (Win16 22:0000).
BOOL CALLBACK GuideDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    GuideDlgInfo* dlgInfo;
    RECT dlgRect;
    POINT centerPt;
    RECT parentRect;
    RECT newRect;
    RECT rect;
    PAINTSTRUCT ps;

    switch (iMsg) {
    case MM_MCINOTIFY:
        break;

    case WM_INITDIALOG: {

        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));

        int dlgXUnit = LOWORD(GetDialogBaseUnits());
        int dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlg(
            GetParent(hDlg),
            hDlg,
            dlgXUnit,
            dlgYUnit);

        GetWindowRect(hDlg, &dlgRect);
        if (GetLastDlgLoc(
                "Guide book",
                &newRect) == 0) {
            GetClientRect(GetParent(hDlg), &parentRect);
            centerPt.x = parentRect.left +
                (parentRect.right - parentRect.left) / 2;
            centerPt.y = parentRect.top +
                (parentRect.bottom - parentRect.top) / 2;
            ClientToScreen(GetParent(hDlg), &centerPt);
            SetWindowPos(
                hDlg,
                0,
                centerPt.x +
                    (dlgRect.left - dlgRect.right) / 2,
                centerPt.y +
                    (dlgRect.top - dlgRect.bottom) / 2,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top,
                SWP_NOZORDER);
        } else {
            SetWindowPos(
                hDlg,
                0,
                newRect.left,
                newRect.top,
                dlgRect.right - dlgRect.left,
                dlgRect.bottom - dlgRect.top,
                SWP_NOZORDER);
        }

        if (Main::cdROMversion != 0) {
            MapDlgControl(
                hDlg,
                kGuideBookPlay,
                dlgXUnit,
                dlgYUnit);
            MapDlgControl(
                hDlg,
                kGuideBookStop,
                dlgXUnit,
                dlgYUnit);
        }
        MapDlgControl(
            hDlg,
            kGuideBookBody,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookClose,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookContents,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookPrevious,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookNext,
            dlgXUnit,
            dlgYUnit);

        dlgInfo = new GuideDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_LOCAL_ALLOC,
                "GuideBookDlgProc",
                0);
            PostQuitMessage(0);
            return 0;
        }

        if (Main::cdROMversion != 0) {
            LoadGuideButton(dlgInfo->playUp, kPlayUp);
            LoadGuideButton(dlgInfo->playDown, kPlayDown);
            LoadGuideButton(dlgInfo->stopUp, kStopUp);
            LoadGuideButton(dlgInfo->stopDown, kStopDown);

            ResizeControl(
                hDlg,
                kGuideBookPlay,
                dlgInfo->playUp.width,
                dlgInfo->playUp.height);
            ResizeControl(
                hDlg,
                kGuideBookStop,
                dlgInfo->stopUp.width,
                dlgInfo->stopUp.height);
        }

        LoadGuideButton(dlgInfo->prevUp, kPreviousUp);
        LoadGuideButton(dlgInfo->prevDown, kPreviousDown);
        LoadGuideButton(dlgInfo->nextUp, kNextUp);
        LoadGuideButton(dlgInfo->nextDown, kNextDown);
        LoadGuideButton(dlgInfo->indexUp, kContentsUp);
        LoadGuideButton(dlgInfo->indexDown, kContentsDown);
        LoadGuideButton(dlgInfo->okUp, kOKUp);
        LoadGuideButton(dlgInfo->okDown, kOKDown);

        SetWindowLongA(hDlg, DWL_USER, (long)dlgInfo);

        ResizeControl(
            hDlg,
            kGuideBookClose,
            dlgInfo->okUp.width,
            dlgInfo->okUp.height);
        ResizeControl(
            hDlg,
            kGuideBookContents,
            dlgInfo->indexUp.width,
            dlgInfo->indexUp.height);
        ResizeControl(
            hDlg,
            kGuideBookPrevious,
            dlgInfo->prevUp.width,
            dlgInfo->prevUp.height);
        ResizeControl(
            hDlg,
            kGuideBookNext,
            dlgInfo->nextUp.width,
            dlgInfo->nextUp.height);

        current_item = (int)lParam;
        if (current_item == 0) {
            ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
        } else {
            ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
        }
        if (current_item == kGuidePageCount - 1) {
            ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
        } else {
            ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
        }
        InitGuideBookPage(hDlg, current_item);
        SetFocus(GetDlgItem(hDlg, kGuideBookClose));
        SendMessageA(hDlg, DM_SETDEFID, kGuideBookClose, 0);

        // The original leaves the busy flag set here.  Its paint path clears
        // the flag and restores the arrow cursor.
        return 0;
    }

    case WM_DESTROY: {
        dlgInfo = GuideDlgInfo::FromWindow(hDlg);

        GetWindowRect(hDlg, &dlgRect);
        Main::hNonModalChild1 = 0;
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc(
            "Guide Book",
            &dlgRect);

        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        break;
    }

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HANDLE)wParam);

    case WM_ACTIVATE:
        if ((short)wParam != 0) {
            InitGuideBookPage(hDlg, current_item);
        } else if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            CloseMCI();
        }
        break;
    case kMenuOpen:
        if (Main::cdROMversion != 0 && Main::soundOn != 0) {
            CloseMCI();
        }
        break;

    case kMenuClose:
        InitGuideBookPage(hDlg, current_item);
        break;
    case WM_ERASEBKGND: {
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(
                (HDC)wParam,
                &rect,
                Main::hBackBrush);
        }
        break;
    }

    case WM_CTLCOLORDLG: {
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        SelectObject((HDC)wParam, Main::hFont);
        return (long)Main::hBackBrush;
    }

    case WM_CTLCOLORSTATIC: {
        SelectPalette((HDC)wParam, Main::hPal, 0);
        RealizePalette((HDC)wParam);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        SelectObject((HDC)wParam, Main::hSmallFont);
        return (long)Main::hBackBrush;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        BeginPaint(hDlg, &ps);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        break;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        dlgInfo = GuideDlgInfo::FromWindow(hDlg);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kGuideBookClose:
                DrawGuideButton(&dlgInfo->okUp, dis->hDC);
                break;
            case kGuideBookPlay:
                DrawGuideButton(&dlgInfo->playUp, dis->hDC);
                break;
            case kGuideBookStop:
                DrawGuideButton(&dlgInfo->stopUp, dis->hDC);
                break;
            case kGuideBookContents:
                DrawGuideButton(&dlgInfo->indexUp, dis->hDC);
                break;
            case kGuideBookPrevious:
                DrawGuideButton(&dlgInfo->prevUp, dis->hDC);
                break;
            case kGuideBookNext:
                DrawGuideButton(&dlgInfo->nextUp, dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kGuideBookClose:
                    DrawGuideButton(&dlgInfo->okDown, dis->hDC);
                    break;
                case kGuideBookPlay:
                    DrawGuideButton(
                        &dlgInfo->playDown,
                        dis->hDC);
                    break;
                case kGuideBookStop:
                    DrawGuideButton(
                        &dlgInfo->stopDown,
                        dis->hDC);
                    break;
                case kGuideBookContents:
                    DrawGuideButton(&dlgInfo->indexDown, dis->hDC);
                    break;
                case kGuideBookPrevious:
                    DrawGuideButton(
                        &dlgInfo->prevDown,
                        dis->hDC);
                    break;
                case kGuideBookNext:
                    DrawGuideButton(
                        &dlgInfo->nextDown,
                        dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kGuideBookClose:
                    DrawGuideButton(&dlgInfo->okUp, dis->hDC);
                    break;
                case kGuideBookPlay:
                    DrawGuideButton(&dlgInfo->playUp, dis->hDC);
                    break;
                case kGuideBookStop:
                    DrawGuideButton(&dlgInfo->stopUp, dis->hDC);
                    break;
                case kGuideBookContents:
                    DrawGuideButton(&dlgInfo->indexUp, dis->hDC);
                    break;
                case kGuideBookPrevious:
                    DrawGuideButton(
                        &dlgInfo->prevUp,
                        dis->hDC);
                    break;
                case kGuideBookNext:
                    DrawGuideButton(&dlgInfo->nextUp, dis->hDC);
                    break;
                }
            }
            break;
        }
        break;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kGuideBookClose:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                CloseMCI();
            }
            EndDialog(hDlg, 1);
            break;

        case kGuideBookPlay:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                char wave_name[kWaveNameLength] = "gb";
                char wave_suffix[kWaveSuffixLength] = ".wav";
                char page_number[kPageNumberLength];

                _itoa(
                    current_item + 1,
                    page_number,
                    10);
                strcat(wave_name, page_number);
                strcat(wave_name, wave_suffix);
                OpenMCI(hDlg, wave_name);
                PlayMCI();
            }
            break;

        case kGuideBookStop:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                StopMCI();
            }
            break;

        case kGuideBookContents:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                StopMCI();
            }
            DialogBoxParamA(
                Main::hSuppInst,
                MAKEINTRESOURCE(kGuideIndexDialog),
                hDlg,
                (DLGPROC)GuideIndexDlgProc,
                0);
            if (current_item == 0) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            }
            if (current_item == kGuidePageCount - 1) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            }
            InitGuideBookPage(hDlg, current_item);
            break;

        case kGuideBookPrevious:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                StopMCI();
            }
            if (current_item > 0) {
                --current_item;
            }
            if (current_item == 0) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            }
            if (current_item == kGuidePageCount - 1) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            }
            InitGuideBookPage(hDlg, current_item);
            break;

        case kGuideBookNext:
            if (Main::cdROMversion != 0 && Main::soundOn != 0) {
                StopMCI();
            }
            if (current_item < kGuidePageCount - 1) {
                ++current_item;
            }
            if (current_item == 0) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookPrevious), SW_SHOW);
            }
            if (current_item == kGuidePageCount - 1) {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_HIDE);
            } else {
                ShowWindow(GetDlgItem(hDlg, kGuideBookNext), SW_SHOW);
            }
            InitGuideBookPage(hDlg, current_item);
            break;
        }
        break;

    default:
        return 0;
    }
    return 1;
}

// GB.CPP (Win16 22:0c6f). InitGuideBookPage reads the shared page selection.
void InitGuideBookPage(HWND hDlg, int page)
{
    char title[kDialogTitleLength];
    HGLOBAL hText = LoadResource(
        Main::hSuppInst,
        FindResourceA(
            Main::hSuppInst,
            (LPCSTR)(current_item + kGuideTextBase),
            RT_RCDATA));

    memset(title, 0, sizeof(title));
    strcpy(title, OT_TEXT_GUIDE_HEADING);
    LoadStringA(
        Main::hSuppInst,
        current_item + kGuideTitleBase,
        title + strlen(title),
        kPageTitleLength);
    SetWindowTextA(hDlg, title);

    LPCSTR text = static_cast<LPCSTR>(LockResource(hText));
    SetWindowTextA(GetDlgItem(hDlg, kGuideBookBody), text);
    UnlockResource(hText);
    FreeResource(hText);
}

// The index lists all 73 page titles and writes the selection to the shared page.
// GB.CPP (Win16 22:0d2c).
BOOL CALLBACK GuideIndexDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    GuideIndexDlgInfo* dlgInfo;
    LPCSTR allocationError = OT_TEXT_LOCAL_ALLOC;
    POINT centerPt;
    RECT dlgRect;
    RECT parentRect;
    RECT rect;
    char text[kPageTitleLength];
    PAINTSTRUCT ps;

    switch (iMsg) {
    case WM_DESTROY: {
        dlgInfo =
            (GuideIndexDlgInfo*)GetWindowLongA(
                hDlg,
                DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        return 1;
    }

    case WM_PAINT: {
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        BeginPaint(hDlg, &ps);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND: {
        HDC hDC = (HDC)wParam;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0) {
            FillRect(
                hDC,
                &rect,
                Main::hBackBrush);
        }
        return 1;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        dlgInfo =
            (GuideIndexDlgInfo*)GetWindowLongA(
                hDlg,
                DWL_USER);

        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kGuideBookClose:
                DrawGuideButton(&dlgInfo->okUp, dis->hDC);
                break;
            case kGuideBookCancel:
                DrawGuideButton(&dlgInfo->cancelUp, dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                switch (wParam) {
                case kGuideBookClose:
                    DrawGuideButton(&dlgInfo->okDown, dis->hDC);
                    break;
                case kGuideBookCancel:
                    DrawGuideButton(&dlgInfo->cancelDown, dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case kGuideBookClose:
                    DrawGuideButton(&dlgInfo->okUp, dis->hDC);
                    break;
                case kGuideBookCancel:
                    DrawGuideButton(&dlgInfo->cancelUp, dis->hDC);
                    break;
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG: {
        int i;

        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));

        UINT dlgXUnit, dlgYUnit;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(
            GetParent(hDlg),
            hDlg,
            dlgXUnit,
            dlgYUnit);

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

        MapDlgControl(
            hDlg,
            kGuideBookIndexList,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookClose,
            dlgXUnit,
            dlgYUnit);
        MapDlgControl(
            hDlg,
            kGuideBookCancel,
            dlgXUnit,
            dlgYUnit);

        SendDlgItemMessageA(
            hDlg,
            kGuideBookIndexList,
            WM_SETFONT,
            (unsigned int)Main::hFont,
            0);
        for (i = 0; i < kGuidePageCount; ++i) {
            LoadStringA(
                Main::hSuppInst,
                i + kGuideTitleBase,
                text,
                kPageTitleLength);
            SendDlgItemMessageA(
                hDlg,
                kGuideBookIndexList,
                LB_ADDSTRING,
                0,
                (long)text);
        }
        SetWindowTextA(hDlg, "Guide Book Index");
        SendDlgItemMessageA(
            hDlg,
            kGuideBookIndexList,
            LB_SETCURSEL,
            current_item,
            0);

        dlgInfo = new GuideIndexDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                allocationError,
                "GuideBookDlgProc",
                0);
            PostQuitMessage(0);
            return 0;
        }

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
        dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);

        ResizeControl(
            hDlg,
            kGuideBookClose,
            dlgInfo->okUp.width,
            dlgInfo->okUp.height);
        ResizeControl(
            hDlg,
            kGuideBookCancel,
            dlgInfo->cancelUp.width,
            dlgInfo->cancelUp.height);
        SetWindowLongA(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, kGuideBookClose));
        SendMessageA(hDlg, DM_SETDEFID, kGuideBookClose, 0);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kGuideBookClose:
            current_item = (int)SendDlgItemMessageA(
                hDlg,
                kGuideBookIndexList,
                LB_GETCURSEL,
                0,
                0);
            EndDialog(hDlg, 1);
            break;

        case kGuideBookCancel:
            EndDialog(hDlg, 1);
            break;
        }
        return 1;

    case WM_CTLCOLORDLG: {
        HDC hDC = (HDC)wParam;
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hFont);
        return (long)Main::hBackBrush;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (long)Main::hBackBrush;
    }

    case MM_MCINOTIFY:
        return 1;
    }

    return 0;
}

#pragma optimize("", on)
