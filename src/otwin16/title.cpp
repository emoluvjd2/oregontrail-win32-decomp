// Show the opening animation and the List of Legends.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "usergame.h"
#include "constants.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "legends.h"
#include "title.h"
#include "log.h"
// TITLE.CPP. Alternate between the title art and the List of Legends.

#include "midi.h"
// MainWindow passes the previous screen in the low word of lParam
// when it creates this dialog. WM_INITDIALOG reads it once.

// The state number identifies the dialog that was active before this one.
// The title dialog skips the opening animation after the score screen.
enum AppState {
    no_state, splash_state, title_state, welcome_state, whoami_state, startdate_state,
    store_state, travel_state, hunt_state, raft_state, edit_state, willvall_state,
    score_state, death_state
};

// Initialization, painting and the timer callback share TitleDlgInfo.
// Toggle selects the view for the next paint.
void InitTitleDlg(HWND hDlg, TitleDlgInfo *dlgInfo);
void PaintTitleDlg(HWND hDlg, TitleDlgInfo *dlgInfo);
void Toggle(HWND hDlg, TitleDlgInfo *dlgInfo);
static int showTitle = 1;

enum {
    kTitleLoad = 0x3e9, kTitleNew = 0x3ea,
    kLegendHeading = 0x3f2, kScoreHeading = 0x3f3,
    kLegendNameFirst = 0x3fc, kLegendRankFirst = 0x406, kLegendScoreFirst = 0x410
};

// Returning from the score dialog opens the list immediately.
int far pascal TitleDlgProc(HWND hDlg,
                           unsigned short iMsg,
                           unsigned short wParam,
                           long lParam)
{
    TitleDlgInfo *dlgInfo;
    int appState = LOWORD(lParam);

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::hNonModalDlg = hDlg;
        if (appState == score_state)
            showTitle = 0;
        else
            showTitle = 1;
        InitTitleDlg(hDlg, dlgInfo);
        return FALSE;

    case WM_DESTROY:
        Main::working = 1;
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        KillTimer(hDlg, dlgInfo->hTimer);
        if (Main::cdROMversion)
            CloseMCI();
        else
            CloseMidi();
        delete dlgInfo;
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }

    case WM_ERASEBKGND:
        // The title and list bitmaps cover the dialog background.
        // Leave it intact until WM_PAINT draws the selected view.
        return TRUE;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        PaintTitleDlg(hDlg, dlgInfo);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case MM_MCINOTIFY:
        // Restart the theme only when playback completed normally.
        if (wParam == MCI_NOTIFY_SUCCESSFUL) {
            if (Main::cdROMversion) {
                PlayMCI();
            } else {
                // The non-CD path still calls PlayMidi. In this build
                // the routine returns immediately without playing.
                PlayMidi(0);
            }
        }
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, RGB(0, 0, 0));
        int id = GetWindowWord(LOWORD(lParam), GWW_ID);
        SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_DRAWITEM:
        // The item identifies the button and its device context.
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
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
                // Draw the pressed version of the selected button.
                if (wParam == kTitleLoad) {
                    dlgInfo->loadBtnDown.Display(dis->hDC);
                } else {
                    dlgInfo->travelBtnDown.Display(dis->hDC);
                }
            } else {
                // Release restores the same image used by ODA_DRAWENTIRE.
                if (wParam == kTitleLoad) {
                    dlgInfo->loadBtnUp.Display(dis->hDC);
                } else {
                    dlgInfo->travelBtnUp.Display(dis->hDC);
                }
            }
            break;
        }
        return TRUE;

    case WM_TIMER:
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        if (wParam == TITLE_TIMER_ID) {
            --dlgInfo->toggleCnt;
            if (dlgInfo->toggleCnt == 0)
                Toggle(hDlg, dlgInfo);
            return FALSE;
        } else
            return TRUE;

    case WM_LBUTTONDOWN:
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        Toggle(hDlg, dlgInfo);
        return TRUE;

    case WM_COMMAND:
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case kTitleNew:
            PostMessage(GetParent(hDlg), OTM_NEW_JOURNEY, 0, 0);
            DestroyWindow(hDlg);
            Main::hNonModalDlg = 0;
            break;
        case kTitleLoad:
            // The journal needs its buffer before LoadGame reads it.
            if (!NewGlobalLogBuf())
                return FALSE;
            if (LoadGame(hDlg)) {
                PostMessage(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            } else {
                DeleteGlobalLogBuf();
            }
            break;
        }
        return TRUE;

    case OTM_CLOSE_AUDIO:
        if (Main::cdROMversion)
            CloseMCI();
        else
            CloseMidi();
        return TRUE;

    case OTM_RESUME:
        if (Main::cdROMversion) {
            OpenMCI(hDlg, "theme.wav");
            PlayMCI();
        } else {
            OpenMidi(hDlg, "theme.mid");
            PlayMidi(0);
        }
        return TRUE;

    case OTM_PAUSE_AUDIO:
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        if (Main::musicOn) {
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        }
        KillTimer(hDlg, dlgInfo->hTimer);
        return TRUE;

    case OTM_RESTART_TIMER:
        dlgInfo = (TitleDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        if (Main::musicOn && !IsIconic(GetParent(hDlg))) {
            if (Main::cdROMversion) {
                OpenMCI(hDlg, "theme.wav");
                PlayMCI();
            } else {
                OpenMidi(hDlg, "theme.mid");
                PlayMidi(0);
            }
        }
        dlgInfo->hTimer = SetTimer(hDlg, TITLE_TIMER_ID,
                                   TITLE_TIMEOUT, 0);
        return TRUE;
    }
    return FALSE;
}

// Each row uses three separate controls for the name, rank and score.
// The dialog reserves ten rows even for a short list. Clear the unused
// rows in each column so they do not show names from an earlier list.
//
// The original leaves retval unset. PaintTitleDlg ignores the result.
int BuildListOfLegends(HWND hDlg, TitleDlgInfo *dlgInfo)
{
    int i;
    int retval;
    signed char text[100];

    // Reload the scores whenever the list becomes visible.
    dlgInfo->legendList.Load();

    // Number the leaders in descending order of score.
    for (i = 0; i < dlgInfo->legendList.numLegends; ++i) {
        memset(text, 0, sizeof(text));
        wsprintf(text, "%2d. ", i + 1);
        strncat(text, dlgInfo->legendList.entries[i].name, LEGEND_NAME_LEN);
        SetWindowText(GetDlgItem(hDlg, i + kLegendNameFirst), text);
    }
    for (i = dlgInfo->legendList.numLegends; i < LEGEND_MAX; ++i) {
        SetWindowText(GetDlgItem(hDlg, i + kLegendNameFirst), "");
    }

    for (i = 0; i < dlgInfo->legendList.numLegends; ++i) {
        memset(text, 0, sizeof(text));
        if (atol(dlgInfo->legendList.entries[i].score) > LEGEND_LEVEL_3)
            LoadString(Main::hInstance, 0x20a, text, sizeof(text));
        else if (atol(dlgInfo->legendList.entries[i].score) > LEGEND_LEVEL_2)
            LoadString(Main::hInstance, 0x209, text, sizeof(text));
        else
            LoadString(Main::hInstance, 0x208, text, sizeof(text));
        SetWindowText(GetDlgItem(hDlg, i + kLegendRankFirst), text);
    }
    for (i = dlgInfo->legendList.numLegends; i < LEGEND_MAX; ++i) {
        SetWindowText(GetDlgItem(hDlg, i + kLegendRankFirst), "");
    }

    for (i = 0; i < dlgInfo->legendList.numLegends; ++i) {
        SetWindowText(GetDlgItem(hDlg, i + kLegendScoreFirst),
                       dlgInfo->legendList.entries[i].score);
    }
    for (i = dlgInfo->legendList.numLegends; i < LEGEND_MAX; ++i) {
        SetWindowText(GetDlgItem(hDlg, i + kLegendScoreFirst), "");
    }
    return retval;
}

// The title and score list share a single dialog. Replacing the view
// changes the visible controls while retaining the background images.

// InitTitleDlg replaces the incoming pointer before using it.
// Later messages retrieve the new state from DWL_USER.
void InitTitleDlg(HWND hDlg, TitleDlgInfo *dlgInfo)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;

    dlgInfo = new TitleDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "TitleDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Leave a ten-pixel border around the dialog. The border stays
    // the same size even when a different system font changes the
    // base units used to place the child controls.
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // Position all score rows, including the ones initially hidden.
    for (i = kLegendHeading; i <= kLegendScoreFirst + 9; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kTitleLoad, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kTitleNew, dlgXUnit, dlgYUnit);

    // Each button has a raised and a pressed image.
    dlgInfo->loadBtnUp.LoadRes(Main::hInstance, 0x3eb);
    dlgInfo->loadBtnDown.LoadRes(Main::hInstance, 0x3ec);
    dlgInfo->travelBtnUp.LoadRes(Main::hInstance, 0x3ed);
    dlgInfo->travelBtnDown.LoadRes(Main::hInstance, 0x3ee);

    // Background for the opening screen.
    dlgInfo->titleDIB.LoadRes(Main::hInstance, 0x0fa0);

    // Background behind the score columns.
    dlgInfo->legendDIB.LoadRes(Main::hInstance, 0x456);

    // The panel rectangle is common to both views.
    dlgInfo->panel.LoadRes(Main::hInstance, 0x0fa4);

    // The initial view lasts two thirty-second ticks.
    dlgInfo->hTimer = SetTimer(hDlg, TITLE_TIMER_ID, TITLE_TIMEOUT, 0);
    dlgInfo->toggleCnt = 2;

    // Wait for the restart message if the main window is minimized.
    if (Main::musicOn && !IsIconic(GetParent(hDlg))) {
        if (Main::cdROMversion) {
            OpenMCI(hDlg, "theme.wav");
            PlayMCI();
        } else {
            OpenMidi(hDlg, "theme.mid");
            PlayMidi(0);
        }
    }

    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
}

// The timer alternates the two views without rebuilding the dialog.
// A paint request can also arrive when the window is uncovered.
// Hide the score columns under the title and reveal them for the list.
void PaintTitleDlg(HWND hDlg, TitleDlgInfo *dlgInfo)
{
    int retval;
    int i;
    HDC hDC;
    RECT rect;
    PAINTSTRUCT ps;

    if (GetUpdateRect(hDlg, &rect, 0)) {
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        if (showTitle != 0) {
            ShowWindow(GetDlgItem(hDlg, kLegendHeading), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, kScoreHeading), SW_HIDE);
            for (i = 0; i < LEGEND_MAX; ++i) {
                ShowWindow(GetDlgItem(hDlg, i + kLegendNameFirst), SW_HIDE);
                ShowWindow(GetDlgItem(hDlg, i + kLegendRankFirst), SW_HIDE);
                retval = ShowWindow(GetDlgItem(hDlg, i + kLegendScoreFirst), SW_HIDE);
            }
            ShowWindow(GetDlgItem(hDlg, kLegendRankFirst), SW_HIDE);
            ShowWindow(GetDlgItem(hDlg, kLegendScoreFirst), SW_HIDE);
            dlgInfo->titleDIB.Display(hDC);
        } else {
            BuildListOfLegends(hDlg, dlgInfo);
            ShowWindow(GetDlgItem(hDlg, kLegendHeading), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, kScoreHeading), SW_SHOW);
            for (i = 0; i < dlgInfo->legendList.numLegends; ++i) {
                ShowWindow(GetDlgItem(hDlg, i + kLegendNameFirst), SW_SHOW);
                ShowWindow(GetDlgItem(hDlg, i + kLegendRankFirst), SW_SHOW);
                ShowWindow(GetDlgItem(hDlg, i + kLegendScoreFirst), SW_SHOW);
            }
            ShowWindow(GetDlgItem(hDlg, kLegendRankFirst), SW_SHOW);
            ShowWindow(GetDlgItem(hDlg, kLegendScoreFirst), SW_SHOW);
            dlgInfo->legendDIB.Display(hDC);
        }

        FillRect(hDC, &dlgInfo->panel.rect, Main::hBackBrush);

        EndPaint(hDlg, &ps);
    }
}

// A timer tick and a click on the background share this operation.
// Each switch gives the title two ticks and the legends one tick.
//
// Redraw immediately so a click changes the screen before returning.
void Toggle(HWND hDlg, TitleDlgInfo *dlgInfo)
{
    if (!Main::enableLegends)
        // Keep the title visible even on a click.
        return;

    if (showTitle) {
        showTitle = 0;
        dlgInfo->toggleCnt = 1;
    } else {
        showTitle = 1;
        dlgInfo->toggleCnt = 2;
    }
    InvalidateRect(hDlg, &dlgInfo->titleDIB.rect, 0);
    UpdateWindow(hDlg);
}
