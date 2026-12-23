// OREGON.CPP, MainWindow::LocalWndProc (Win16 34:185c).
#include <windows.h>
#include "application_runtime_lifecycle.h"
#include "../hunt/hunt_outcome.h"
#include "../trade/supplies.h"
#include "../trail/usergame.h"
#include "../audio/playback.h"
#include <string.h>
#include "application_messages.h"
#include "oregon.h"
#include "../trail/log.h"
#include "../trail/landmark.h"

#include "gendlg.h"
#include "main.h"

struct HWND__;
typedef BOOL CALLBACK GameDialog(HWND, UINT, WPARAM, LPARAM);
GameDialog HuntResultsDlgProc;
GameDialog WillVallDlgProc;
BOOL CALLBACK DeathDlgProc(HWND__*, UINT, WPARAM, LPARAM);
BOOL CALLBACK HuntDlgProc(HWND__*, UINT, WPARAM, LPARAM);
GameDialog WelcomeDlgProc;
GameDialog TitleDlgProc;
GameDialog StartDateDlgProc;
GameDialog RaftDlgProc;
GameDialog WhoAmIDlgProc;
GameDialog TravelDlgProc;
GameDialog StoreDlgProc;
GameDialog ScoreDlgProc;

enum { kHuntLimit = 200, kSoloHuntLimit = 100 };

long MainWindow::LocalWndProc(
        unsigned int iMessage,
        unsigned int wParam,
        long lParam)
{
    switch (iMessage) {
    default:
        return DefWindowProcA(hWnd, iMessage, wParam, lParam);

    case WM_CREATE:
        return 0;

    case WM_DESTROY:
        CheckGameSave();
        CleanupChildren();
        if (appState == kWillametteValleyState) {
            CheckLogSave();
        }
        DeleteGlobalLogBuf();
        {
            RECT rect;
            GetWindowRect(hWnd, &rect);
            if (IsIconic(hWnd) == 0) {
                SaveLastDlgLoc(
                    "Oregon Trail Window",
                    &rect);
            }
        }
        WinHelpA(hWnd, 0, 2, 0);
        PostQuitMessage(0);
        return 0;

    case WM_SIZE:
        if (wParam == 1 && appState == kSplashState) {
            KillTimer(hWnd, kSplashTimer);
            if (Main::cdROMversion != 0) {
                CloseMCI();
            } else {
                CloseMidi();
            }
        } else if (wParam == 0) {
            if (appState == kSplashState) {
                PostMessageA(hWnd, OTM_SHOW_TITLE, 0, 0);
                if (Main::cdROMversion != 0) {
                    CloseMCI();
                } else {
                    CloseMidi();
                }
            } else if (IsWindow(Main::hNonModalDlg) != 0 &&
                IsIconic(hWnd) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    OTM_RESTART_TIMER,
                    0,
                    0);
            }
        }
        return 0;

    case WM_PAINT:
        Paint();
        return 0;

    case WM_QUERYENDSESSION:
        return CheckGameSave() != 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_ACTIVATEAPP:
        if (IsWindow(Main::hNonModalDlg) != 0) {
            if (wParam == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    OTM_PAUSE_AUDIO,
                    0,
                    0);
            } else if (IsIconic(hWnd) == 0) {
                UnrealizeObject(Main::hPal);
                InvalidateRect(
                    Main::hNonModalDlg,
                    0,
                    1);
                PostMessageA(
                    Main::hNonModalDlg,
                    OTM_RESTART_TIMER,
                    0,
                    0);
            }
        }
        return 0;

    case WM_SETCURSOR:
        return SelectDialogCursor(
            Main::working,
            (HWND)wParam);

    case WM_SYSCOMMAND:
        if (wParam == SC_CLOSE) {
            if (CheckScore() != 0) {
                PostMessageA(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            } else {
                if (CheckGameSave() != 0) {
                    DestroyWindow(hWnd);
                }
            }
        } else {
            return DefWindowProcA(hWnd, iMessage, wParam, lParam);
        }
        // A handled system close falls through to the ordinary command route.

    case WM_COMMAND:
        {
            unsigned short command = static_cast<unsigned short>(wParam);
            if (command >= IDM_NEWGAME && command <= IDM_EXIT) {
                ProcessFileMenu(wParam, lParam);
            } else if (command >= IDM_UNDO && command <= IDM_DELETE) {
                ProcessEditMenu(wParam, static_cast<unsigned int>(lParam));
            } else if (command >= IDM_INTRODUCTION && command <= IDM_HUNT) {
                ProcessGameMenu(wParam, lParam);
            } else if (command >= IDM_HLPCONTENTS && command <= IDM_ABOUT) {
                ProcessHelpMenu(wParam, lParam);
            }
            return 0;
        }

    case WM_TIMER:
        if (wParam == kSplashTimer) {
            KillTimer(hWnd, kSplashTimer);
            showSplash = 0;
            Main::working = 0;
            SetCursor(LoadCursorA(0, IDC_ARROW));
            PostMessageA(hWnd, OTM_SHOW_TITLE, 0, 0);
            delete splash;
            splash = 0;

            if (Main::cdROMversion != 0) {
                CloseMCI();
            } else {
                CloseMidi();
            }
            return 0;
        }
        return 1;

    case WM_MENUSELECT:
        // Win32 zero-extends the high word before comparing against -1.
        // This leaves the original menu dismissal branch unreachable.
        if (lParam == 0 && static_cast<unsigned short>(wParam >> 16) == -1) {
            if (IsWindow(Main::hNonModalDlg) != 0 &&
                IsIconic(Main::hNonModalDlg) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    OTM_MENU_CLOSE,
                    0,
                    0);
            }
            return 1;
        }

        if (Main::hNonModalDlg != 0) {
            PostMessageA(
                Main::hNonModalDlg,
                OTM_PAUSE,
                0,
                0);
        }
        SetMenus((HMENU)lParam);
        return 0;

    case WM_PALETTECHANGED:
        if (hWnd == (HWND)wParam ||
             Main::hNonModalDlg ==
                (HWND)wParam) {
            return 0;
        }

        // A palette change in another window also requires realization here.
    case WM_QUERYNEWPALETTE:
        {
            HDC hDC = GetDC(hWnd);
            SelectPalette(hDC, Main::hPal, 0);
            unsigned int num_changed = RealizePalette(hDC);
            ReleaseDC(hWnd, hDC);
            if (num_changed != 0) {
                InvalidateRect(hWnd, 0, 1);
            }
            return num_changed;
        }

    case OTM_SHOW_TITLE:
        CleanupChildren();
        DeleteGlobalLogBuf();
        showSplash = 0;
        Main::newGameData = 0;
        Main::newLogData = 0;
        nonModalDlgProcInst = TitleDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00d3),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            appState);
        appState = kTitleState;
        return 0;

    case OTM_NEW_JOURNEY:
        CleanupChildren();
        CUserGame::usergame->NewGame();
        firstShop = 1;
        if (NewGlobalLogBuf() == 0) {
            return 0;
        }
        CLandmark::landmark->InitData(0);
        appState = kWelcomeState;
        nonModalDlgProcInst = WelcomeDlgProc;
        CreateDialogParamA(
            Main::hSuppInst,
            MAKEINTRESOURCE(0x00d4),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            (LPARAM)CUserGame::usergame);
        return 0;

    case OTM_CHOOSE_PARTY:
        CleanupChildren();
        appState = kWhoAmIState;
        CUserGame::usergame->InitNames();
        nonModalDlgProcInst = WhoAmIDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00d5),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        return 0;

    case OTM_CHOOSE_START_DATE:
        CleanupChildren();
        appState = kStartDateState;
        nonModalDlgProcInst = StartDateDlgProc;
        CreateDialogParamA(
            Main::hSuppInst,
            MAKEINTRESOURCE(0x00d6),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        return 0;

    case OTM_SHOW_STORE:
        CleanupChildren();
        appState = kStoreState;
        nonModalDlgProcInst = StoreDlgProc;
        CreateDialogParamA(
            Main::hSuppInst,
            MAKEINTRESOURCE(0x00d7),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            firstShop);
        return 0;

    case OTM_SHOW_TRAIL:
        CleanupChildren();
        appState = kTravelState;
        firstShop = 0;
        nonModalDlgProcInst = TravelDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00d8),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        return 0;

    case OTM_START_HUNT: {
        appState = kHuntState;
        CleanupChildren();
        nonModalDlgProcInst = (DialogProc)HuntDlgProc;
        HWND hDlg = CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_HUNT),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            appState != kTravelState);
        if (hDlg != 0) {
            PostMessageA(hDlg, OTM_START_HUNT, 0, 0);
        }
        return 0;
    }

    case OTM_HUNT_RESULTS: {
        HuntResultsInfo* hr = (HuntResultsInfo*)lParam;
        hr->poundsCarriedBack = hr->poundsShot;

        if (CUserGame::usergame->PeopleCount() > 1 &&
            hr->poundsCarriedBack > kHuntLimit) {
            hr->poundsCarriedBack = kHuntLimit;
        } else if (CUserGame::usergame->PeopleCount() == 1 &&
                   hr->poundsCarriedBack > kSoloHuntLimit) {
            hr->poundsCarriedBack = kSoloHuntLimit;
        }

        // The hunters can bring back more than the wagon has room for.
        // Count the provisions already on board before adding fresh meat.
        if (hr->poundsCarriedBack + CUserGame::usergame->GetTotalFood() <= foodmax) {
            hr->poundsAccumulated = hr->poundsCarriedBack;
        } else {
            hr->poundsAccumulated = foodmax - CUserGame::usergame->GetTotalFood();
        }

        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_HUNT_RESULTS),
            hWnd,
            (DLGPROC)HuntResultsDlgProc,
            lParam);

        // Read the result and current journey again after the modal dialog.
        CUserGame::usergame->SetBullets(CUserGame::usergame->GetBullets() - hr->bulletsUsed);
        short food = CUserGame::usergame->GetPerishableFood() + hr->poundsAccumulated;
        CUserGame::usergame->SetPerishableFood(food);
        if (hr->poundsShot > 0) {
            CUserGame::usergame->SetLastHunt(CUserGame::usergame->GetTotalMiles());
        }
        BuildHuntResultsMsg(hr);
        appState = kTravelState;
        return 0;
    }

    case OTM_START_RAFTING: {
        CleanupChildren();
        appState = kRaftState;
        nonModalDlgProcInst = RaftDlgProc;
        HWND hDlg = CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_RAFT),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        if (hDlg != 0) {
            PostMessageA(hDlg, OTM_START_RAFTING, 0, 0);
        }
        return 0;
    }

    case OTM_RAFTING_FINISHED:
        if (CUserGame::usergame->PeopleCount() > 0) {
            PostMessageA(hWnd, OTM_ARRIVE_IN_VALLEY, 0, 0);
        } else {
            PostMessageA(hWnd, OTM_SHOW_DEATH, 0, 0);
        }
        return 0;

    case OTM_JOURNAL_SETFOCUS:
        hEditBox = (HWND)wParam;
        appState = kEditState;
        return 0;

    case OTM_JOURNAL_KILLFOCUS:
        appState = kTravelState;
        hEditBox = 0;
        return 0;

    case OTM_ARRIVE_IN_VALLEY:
        CleanupChildren();
        appState = kWillametteValleyState;
        nonModalDlgProcInst =
            WillVallDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00db),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        return 0;

    case OTM_SHOW_VALLEY_SUMMARY:
        CleanupChildren();
        appState = kScoreState;
        nonModalDlgProcInst =
            ScoreDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00dc),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            0);
        return 0;

    case OTM_SHOW_DEATH:
        CleanupChildren();
        nonModalDlgProcInst = (DialogProc)DeathDlgProc;
        CreateDialogParamA(
            Main::hInstance,
            MAKEINTRESOURCE(0x00dd),
            hWnd,
            (DLGPROC)nonModalDlgProcInst,
            appState);
        appState = kDeathState;
        return 0;

    case OTM_REFRESH_LEGENDS:
        if (appState == kTitleState || appState == kScoreState) {
            SendMessageA(
                Main::hNonModalDlg,
                OTM_REFRESH_LEGENDS,
                0,
                0);
        }
        return 0;
    }
}
