#include "main.h"
#include "../trail/log.h"
#include <windows.h>
#include <mmsystem.h>
#include "loadsave.h"
#include "title.h"
#include <stdlib.h>
#include <string.h>
#include "gendlg.h"
#include "application_runtime_lifecycle.h"
#include "application_messages.h"
#include "../audio/playback.h"

static int showTitle = 1;

// Choose the wave device for the CD edition and MIDI for the other edition.
static inline void PlayTitleTheme(HWND hDlg)
{
    if (Main::cdROMversion != 0) {
        OpenMCI(hDlg, "theme.wav");
        PlayMCI();
    } else {
        OpenMidi(hDlg, "theme.mid");
        PlayMidi(0);
    }
}

static inline void CloseTitleTheme()
{
    if (Main::cdROMversion != 0) {
        CloseMCI();
    } else {
        CloseMidi();
    }
}

// TITLE.CPP (Win16 12:0000).
BOOL CALLBACK TitleDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    TitleDlgInfo* dlgInfo;

    switch (iMsg) {
    case WM_DESTROY:
        Main::working = 1;
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        KillTimer(hDlg, dlgInfo->hTimer);
        CloseTitleTheme();
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        return 1;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        PaintTitleDlg(hDlg, dlgInfo);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return 1;

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == kTitleLoad) {
                dlgInfo->loadBtnUp.Display(dis->hDC);
            } else {
                dlgInfo->travelBtnUp.Display(dis->hDC);
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0) {
                if (wParam == kTitleLoad) {
                    dlgInfo->loadBtnDown.Display(dis->hDC);
                } else {
                    dlgInfo->travelBtnDown.Display(dis->hDC);
                }
            } else {
                if (wParam == kTitleLoad) {
                    dlgInfo->loadBtnUp.Display(dis->hDC);
                } else {
                    dlgInfo->travelBtnUp.Display(dis->hDC);
                }
            }
            break;
        }
        return 1;
    }
    case WM_INITDIALOG: {
        Main::hNonModalDlg = hDlg;
        if (lParam == kScoreState) {
            showTitle = 0;
        } else {
            showTitle = 1;
        }
        // The original passes the unused slot here. InitTitleDlg assigns
        // the pointer before reading it and stores it in DWL_USER.
        InitTitleDlg(hDlg, dlgInfo);
        return 0;
    }

    case WM_COMMAND:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case kTitleLoad:
            if (!NewGlobalLogBuf()) {
                return 0;
            }
            if (LoadGame(hDlg)) {
                PostMessageA(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            } else {
                DeleteGlobalLogBuf();
            }
            break;
        case kTitleNew:
            PostMessageA(GetParent(hDlg), OTM_NEW_JOURNEY, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        }
        return 1;

    case WM_TIMER:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (wParam == kTitleTimer) {
            if (--dlgInfo->toggleCnt == 0) {
                Toggle(hDlg, dlgInfo);
            }
            return 0;
        }
        return 1;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC:
        SelectPalette((HDC)wParam, Main::hPal, FALSE);
        RealizePalette((HDC)wParam);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        SelectObject((HDC)wParam, Main::hFont);
        return (int)Main::hBackBrush;
    case WM_LBUTTONDOWN:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        Toggle(hDlg, dlgInfo);
        return 1;
    case MM_MCINOTIFY:
        if (wParam == MCI_NOTIFY_SUCCESSFUL) {
            if (Main::cdROMversion != 0) {
                PlayMCI();
            } else {
                PlayMidi(0);
            }
        }
        return 1;

    case OTM_PAUSE_AUDIO:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (Main::musicOn != 0) {
            CloseTitleTheme();
        }
        KillTimer(hDlg, dlgInfo->hTimer);
        return 1;

    case OTM_RESTART_TIMER:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (Main::musicOn != 0 &&
            IsIconic(GetParent(hDlg)) == 0) {
            PlayTitleTheme(hDlg);
        }
        dlgInfo->hTimer = SetTimer(hDlg, kTitleTimer, kTitleIdleInterval, 0);
        return 1;

    case 0x046a:
        PlayTitleTheme(hDlg);
        return 1;

    case 0x046b:
        CloseTitleTheme();
        return 1;

    case OTM_REFRESH_LEGENDS:
        dlgInfo = (TitleDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        BuildListOfLegends(hDlg, dlgInfo);
        return 0;
    }

    return 0;
}

// TITLE.CPP, lines 240-282.
int BuildListOfLegends(HWND hDlg, TitleDlgInfo* dlgInfo)
{
    LegendList& list = dlgInfo->legendList;
    int i;
    union {
        char text[100];
        int retval;
    } label;

    list.Load();

    for (i = 0; i < list.numLegends; ++i) {
        memset(label.text, 0, sizeof(label.text));
        wsprintfA(label.text, "%2d. ", i + 1);
        strncat(label.text, dlgInfo->legendList.entries[i].name,
                sizeof(list.entries[i].name));
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendNameFirst), label.text);
    }
    for (i = list.numLegends; i < 10; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendNameFirst), "");
    }

    for (i = 0; i < list.numLegends; ++i) {
        memset(label.text, 0, sizeof(label.text));
        if (atol(dlgInfo->legendList.entries[i].score) > 5999) {
            LoadStringA(Main::hInstance, 0x20a, label.text, sizeof(label.text));
        } else if (atol(dlgInfo->legendList.entries[i].score) > 3999) {
            LoadStringA(Main::hInstance, 0x209, label.text, sizeof(label.text));
        } else {
            LoadStringA(Main::hInstance, 0x208, label.text, sizeof(label.text));
        }
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendRankFirst), label.text);
    }
    for (i = list.numLegends; i < 10; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendRankFirst), "");
    }

    for (i = 0; i < list.numLegends; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendScoreFirst),
                       dlgInfo->legendList.entries[i].score);
    }
    for (i = list.numLegends; i < 10; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLegendScoreFirst), "");
    }

    // Both callers ignore the first word of the last label. With no
    // entries the original returns an uninitialized word.
    return label.retval;
}

// TITLE.CPP, lines 289-355.
// Prepare both the title and score screens in one dialog. The idle timer
// uses toggleCnt to decide when to switch between them.
void InitTitleDlg(HWND hDlg, TitleDlgInfo* dlgInfo)
{
    RECT parentRect;
    POINT pt;
    int dlgXUnit;
    int dlgYUnit;
    int i;

    dlgInfo = new TitleDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_LOCAL_ALLOC,
            "TitleDlgProc",
            0);
        PostQuitMessage(0);
        return;
    }

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(
        hDlg,
        0,
        pt.x,
        pt.y,
        (parentRect.right - parentRect.left) - 20,
        (parentRect.bottom - parentRect.top) - 20,
        SWP_NOZORDER);

    // Map the heading and all ten score rows now. The idle timer later
    // switches views without creating another dialog.
    for (i = kLegendHeading; i <= kLegendScoreFirst + 9; ++i) {
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    }
    MapDlgControl(hDlg, kTitleLoad, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kTitleNew, dlgXUnit, dlgYUnit);

    dlgInfo->loadBtnUp.LoadRes(Main::hInstance, 0x3eb);
    dlgInfo->loadBtnDown.LoadRes(Main::hInstance, 0x3ec);
    dlgInfo->travelBtnUp.LoadRes(Main::hInstance, 0x3ed);
    dlgInfo->travelBtnDown.LoadRes(Main::hInstance, 0x3ee);
    dlgInfo->titleDIB.LoadRes(Main::hInstance, 0x0fa0);
    dlgInfo->legendDIB.LoadRes(Main::hInstance, 0x456);
    dlgInfo->panel.LoadRes(
        Main::hInstance,
        MAKEINTRESOURCE(0x0fa4));

    // The first toggle comes after two 30-second ticks. The score
    // screen then gets one tick before returning to the title.
    dlgInfo->hTimer = SetTimer(hDlg, kTitleTimer, kTitleIdleInterval, 0);
    dlgInfo->toggleCnt = 2;

    if (Main::musicOn != 0 &&
        IsIconic(GetParent(hDlg)) == 0) {
        PlayTitleTheme(hDlg);
    }

    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, kTitleLoad, dlgInfo->loadBtnUp.width, dlgInfo->loadBtnUp.height);
    ResizeControl(hDlg, kTitleNew, dlgInfo->travelBtnUp.width, dlgInfo->travelBtnUp.height);
    BuildListOfLegends(hDlg, dlgInfo);
    ShowWindow(hDlg, SW_SHOW);
}

// TITLE.CPP (Win16 12:0a3a).
// Hide all score controls for the title picture. On the legends screen,
// show the headings and the rows populated by the current list.
void PaintTitleDlg(HWND hDlg, TitleDlgInfo* dlgInfo)
{
    int i;
    RECT rect;
    PAINTSTRUCT ps;
    HDC hDC;

    if (GetUpdateRect(hDlg, &rect, 0) == 0) {
        return;
    }

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    if (showTitle != 0) {
        ShowWindow(GetDlgItem(hDlg, kLegendHeading), SW_HIDE);
        ShowWindow(GetDlgItem(hDlg, kScoreHeading), SW_HIDE);
        for (i = 0; i < 10; ++i) {
            ShowWindow(GetDlgItem(hDlg, i + kLegendNameFirst), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, i + kLegendRankFirst), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, i + kLegendScoreFirst), SW_HIDE);
        }
        ShowWindow(GetDlgItem(hDlg, kLegendRankFirst), SW_HIDE);
        ShowWindow(GetDlgItem(hDlg, kLegendScoreFirst), SW_HIDE);
        dlgInfo->titleDIB.Display(hDC);
    } else {
        dlgInfo->legendDIB.Display(hDC);
        ShowWindow(GetDlgItem(hDlg, kLegendHeading), SW_SHOW);
        ShowWindow(GetDlgItem(hDlg, kScoreHeading), SW_SHOW);
        for (i = 0; i < dlgInfo->legendList.numLegends; ++i) {
            ShowWindow(GetDlgItem(hDlg, i + kLegendNameFirst), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, i + kLegendRankFirst), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, i + kLegendScoreFirst), SW_SHOW);
        }
        ShowWindow(GetDlgItem(hDlg, kLegendRankFirst), SW_SHOW);
        ShowWindow(GetDlgItem(hDlg, kLegendScoreFirst), SW_SHOW);
    }
    FillRect(
        hDC,
        &dlgInfo->panel.rect,
        Main::hBackBrush);
    EndPaint(hDlg, &ps);
}

// TITLE.CPP, lines 408-423.
// Give the title two timer intervals and the legends one. Only the
// picture area needs an immediate repaint when the view changes.
void Toggle(HWND hDlg, TitleDlgInfo* dlgInfo)
{
    if (!Main::enableLegends)
        return;
    if (showTitle) {
        showTitle = 0;
        dlgInfo->toggleCnt = 1;
    } else {
        showTitle = 1;
        dlgInfo->toggleCnt = 2;
    }
    InvalidateRect(hDlg, (const RECT*)&dlgInfo->titleDIB.rect, 0);
    UpdateWindow(hDlg);
}

RaisedPanel::RaisedPanel()
{
    rect.left = 0;
    rect.top = 0;
    rect.right = 0;
    rect.bottom = 0;
}
