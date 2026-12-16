#include "main.h"
// OREGON.CPP. Win16 line records place these dialogs at lines 174 and 238.
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <string.h>
#include "oregon.h"
#include "application_runtime_lifecycle.h"

char MainWindow::szClassName[14] = "OTMainWindow";
int MainWindow::registered = 0;

// Select the speed preset using thresholds of 4 and 8. Only OK writes
// the chosen speed to the game settings and the INI file.
BOOL CALLBACK SimSpeedDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    char numStr[2];
    POINT centerPt;
    RECT dlgRect;
    RECT parentRect;
    int curSimSpeed;

    switch (iMsg) {
    case WM_INITDIALOG:
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        // A value between presets selects the lower speed. Values below
        // the first threshold all select 2.
        if (Main::simSpeed >= 8) {
            CheckDlgButton(hDlg, RBTN_SIMSPEED_8, 1);
            return 0;
        }

        if (Main::simSpeed >= 4) {
            CheckDlgButton(hDlg, RBTN_SIMSPEED_4, 1);
            return 0;
        }

        CheckDlgButton(hDlg, RBTN_SIMSPEED_2, 1);
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            if (IsDlgButtonChecked(hDlg, RBTN_SIMSPEED_8) != 0) {
                curSimSpeed = 8;
            } else {
                curSimSpeed = (IsDlgButtonChecked(hDlg, RBTN_SIMSPEED_4) == 0) ? 2 : 4;
            }

            // Only the three single-digit presets reach the INI file. The
            // second character of numStr holds the terminator.
            Main::simSpeed = curSimSpeed;
            _itoa(curSimSpeed, numStr, 10);
            WritePrivateProfileStringA(
                "Game Configuration",
                "simulation speed",
                numStr,
                Main::iniFileName);
            EndDialog(hDlg, curSimSpeed);
            return 1;

        case BTN_CANCEL:
            EndDialog(hDlg, 0);
            return 1;

        default:
            return 0;
        }

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        return (int)GetStockObject(WHITE_BRUSH);

    default:
        return 0;
    }
}

// Show one of four time limits in seconds. OK updates the current limit
// and its INI entry. Cancel leaves both unchanged.
BOOL CALLBACK HuntTimeDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    POINT centerPt;
    RECT dlgRect;
    char numStr[4];
    RECT parentRect;
    int curHuntTime;

    switch (iMsg) {
    case WM_INITDIALOG:
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left + (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top + (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        // Round down to an offered limit, with 20 seconds as the minimum.
        // Opening the dialog alone leaves a custom value intact.
        if (Main::huntTime >= 120) {
            CheckDlgButton(hDlg, RBTN_HUNTTIME_120, 1);
            return 1;
        }

        if (Main::huntTime >= 60) {
            CheckDlgButton(hDlg, RBTN_HUNTTIME_60, 1);
            return 1;
        }

        if (Main::huntTime >= 40) {
            CheckDlgButton(hDlg, RBTN_HUNTTIME_40, 1);
            return 1;
        }

        CheckDlgButton(hDlg, RBTN_HUNTTIME_20, 1);
        return 1;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            // Convert the radio selection back to seconds. The shortest limit
            // also serves as the fallback if no longer duration is checked.
            if (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_120) != 0) {
                curHuntTime = 120;
            } else if (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_60) != 0) {
                curHuntTime = 60;
            } else {
                curHuntTime = (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_40) == 0) ? 20 : 40;
            }

            Main::huntTime = curHuntTime;
            _itoa(curHuntTime, numStr, 10);
            WritePrivateProfileStringA(
                "Game Configuration",
                "hunt time",
                numStr,
                Main::iniFileName);
            EndDialog(hDlg, curHuntTime);
            return 1;

        case BTN_CANCEL:
            EndDialog(hDlg, 0);
            return 1;

        default:
            return 0;
        }

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        return (int)GetStockObject(WHITE_BRUSH);

    default:
        return 0;
    }
}

// Flip the check mark by command ID in the third submenu. The insLoc
// argument does not affect the lookup.
void MainWindow::ToggleItem(
    int itemID,
    int insLoc)
{
    HMENU hMenu = GetSubMenu(GetMenu(hWnd), 2);
    UINT item = itemID;
    if (GetMenuState(hMenu, item, MF_BYCOMMAND) & MF_CHECKED) {
        CheckMenuItem(hMenu, item, MF_UNCHECKED);
    } else {
        CheckMenuItem(hMenu, item, MF_CHECKED);
    }
    DrawMenuBar(hWnd);
}
