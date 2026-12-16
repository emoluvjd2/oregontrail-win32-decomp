// OREGON.CPP, lines 1025-1543.
// Frame, splash screen, window procedure and lifetime.
#include "window.h"
#include "hunting.h"
#include "gamevars.h"
#include "app/display_mode.h"
#include "landmark.h"
#include "trail/route.h"
#include "eventapi.h"
#include "log.h"
#include "oregon.h"

#ifndef OTWIN_GROUPED
#include "midi.h"
#include "app/display_state.inl"
#endif
void MainWindow::LoadFrame()
{
    tagRECT rect;

    // Move the lower frame up if it would extend below the client area.
    GetClientRect(hWnd, &rect);
    frame1.LoadRes(Main::hInstance, FRAME1);
    frame2.LoadRes(Main::hInstance, FRAME2);
    frame3.LoadRes(Main::hInstance, FRAME3);
    frame4.LoadRes(Main::hInstance, FRAME4);
    if (frame4.rect.bottom > rect.bottom) {
        frame4.y = frame4.rect.top = rect.bottom - frame4.height;
        frame4.rect.bottom = rect.bottom;
    }
}

// Clamp the splash to the client area. The source DIB itself keeps its
// original dimensions, so the destination rectangle controls the fit.

#if __BORLANDC__ >= 0x500
// BC5 needs 286 pushes for the splash constructor and cursor ordinals.
// Restore 386 mode for the main handler and 32-bit pointer tests.
#pragma option -2
#endif
void MainWindow::LoadSplash()
{
    tagRECT rect;
    // Allow ten pixels on each side of the splash image.
    GetClientRect(hWnd, &rect);
    splash = new DIBObj(Main::hInstance, SPLASH);
    if (splash->height > rect.bottom - rect.top - 20) {
        splash->height = rect.bottom - rect.top - 20;
        splash->rect.bottom = splash->rect.top + splash->height;
    }
    if (splash->width > rect.right - rect.left - 20) {
        splash->width = rect.right - rect.left - 20;
        splash->rect.right = splash->rect.left + splash->width;
    }
}
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif

// The frame owns the sequence of game windows. Each child sends an
// OTM message when it finishes. LocalWndProc checks the result and
// moves to the next screen or returns to the current trip.
long MainWindow::LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam)
{
    enum { kHuntLimit = 200, kSoloHuntLimit = 100 };
    RECT rect;
    HDC hDC;
    HWND hDlg;

    switch (iMessage) {
    case WM_CREATE:
        return 0;
    case WM_DESTROY:

        CheckGameSave();
        CleanupChildren();
        // The journal survives closing the travel window. Offer to save
        // it once more on exit from the valley.
        if (appState == willvall_state)
            CheckLogSave();
        DeleteGlobalLogBuf();
        GetWindowRect(hWnd, &rect);
        if (!IsIconic(hWnd))
            SaveLastDlgLoc("Oregon Trail Window", &rect);

        WinHelp(hWnd, 0, HELP_QUIT, 0);
        PostQuitMessage(0);
        return 0;
    case WM_QUERYENDSESSION:

        if (CheckGameSave())
            return TRUE;
        else
            return FALSE;
    case WM_ERASEBKGND:

        // Paint draws the frame. Suppress the normal background erasure.
        return TRUE;
    case WM_PALETTECHANGED:

        if (hWnd == wParam || wParam == Main::hNonModalDlg)
            return 0;
    case WM_QUERYNEWPALETTE:
        // A palette change from another window falls through here.
        // Repaint only if realizing our palette changed an entry.
        hDC = GetDC(hWnd);
        SelectPalette(hDC, Main::hPal, 0);
#if __BORLANDC__ >= 0x500
        // BC5 rejects a local initializer crossed by another case label.
        unsigned int num_changed;
        num_changed = RealizePalette(hDC);
#else
        unsigned int num_changed = RealizePalette(hDC);
#endif
        ReleaseDC(hWnd, hDC);

        if (num_changed > 0)
            InvalidateRect(hWnd, 0, TRUE);

        return num_changed;
    case WM_ACTIVATEAPP:

        if (IsWindow(Main::hNonModalDlg)) {
            if (!wParam) {
                PostMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
            } else if (!IsIconic(hWnd)) {
                UnrealizeObject(Main::hPal);
                InvalidateRect(Main::hNonModalDlg, 0, TRUE);
                PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            }
        }
        return 0;
    case WM_PAINT:

        Paint();
        return 0;
    case WM_SIZE:
        // Minimizing ends the splash timer. On restore, go directly to
        // the title or restart the active dialog timer.
        if (wParam == SIZE_MINIMIZED && appState == splash_state) {
            KillTimer(hWnd, SPLASH_TIMER_ID);
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        } else if (wParam == SIZE_RESTORED) {
            if (appState == splash_state) {
                PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
                if (Main::cdROMversion)
                    CloseMCI();
                else
                    CloseMidi();
            } else {
                if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
                    PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            }
        }
        return 0;
    case WM_TIMER:

        if (wParam == SPLASH_TIMER_ID) {
            KillTimer(hWnd, SPLASH_TIMER_ID);
            showSplash = 0;
            Main::working = 0;
            SetCursor(LoadCursor(0, IDC_ARROW));
            PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
            delete splash;
            splash = 0;
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
            return 0;
        } else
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
    case WM_MENUSELECT:

        // A null menu and all selection flags set mean the menu closed.
        if (HIWORD(lParam) == 0 && LOWORD(lParam) == 0xffff) {
            // Let the active dialog resume animation when the menu releases control.
            if (IsWindow(Main::hNonModalDlg) &&
                !IsIconic(Main::hNonModalDlg))
                PostMessage(Main::hNonModalDlg, OTM_MENU_CLOSE, 0, 0);
            return TRUE;
        } else {
            if (Main::hNonModalDlg)
                PostMessage(Main::hNonModalDlg, OTM_PAUSE, 0, 0);
            SetMenus(wParam);
            return 0;
        }
    case WM_SYSCOMMAND:

        if (wParam == SC_CLOSE) {
            if (CheckScore())
                PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            else if (CheckGameSave())
                DestroyWindow(hWnd);

        } else
            return DefWindowProc(hWnd, iMessage, wParam, lParam);
    case WM_COMMAND:

        if (wParam >= IDM_NEWGAME && wParam <= IDM_EXIT)
            ProcessFileMenu(wParam, lParam);
        else if (wParam >= IDM_UNDO && wParam <= IDM_DELETE)
            ProcessEditMenu(wParam, lParam);
        else if (wParam >= IDM_INTRODUCTION && wParam <= IDM_HUNT)
            ProcessGameMenu(wParam, lParam);
        else if (wParam >= IDM_HLPCONTENTS && wParam <= IDM_ABOUT)
            ProcessHelpMenu(wParam, lParam);
        return 0;
    case OTM_SHOW_TITLE:
        // The old journey and its journal end at the title screen.
        CleanupChildren();
        DeleteGlobalLogBuf();
        showSplash = 0;
        Main::newGameData = 0;
        Main::newLogData = 0;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)TitleDlgProc,
                                               Main::hInstance);
        CreateDialogParam(Main::hInstance,
                          MAKEINTRESOURCE(211),
                          hWnd,
                          nonModalDlgProcInst,
                          appState);
        appState = title_state;
        return 0;
    case OTM_NEW_JOURNEY:

        CleanupChildren();
        Game::usergame->NewGame();
        firstShop = 1;

        // Allocate a journal before creating the first travel dialog.
        if (!NewGlobalLogBuf())
            return 0;

        // The new journey starts in Independence.
        Route::landmark->InitData(independence);
        appState = welcome_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WelcomeDlgProc, Main::hInstance);
        CreateDialogParam(Main::hSuppInst,
                          MAKEINTRESOURCE(212),
                          hWnd,
                          nonModalDlgProcInst,
                          (LPARAM)Game::usergame);
        return 0;
    case OTM_CHOOSE_PARTY:

        CleanupChildren();
        appState = whoami_state;
        Game::usergame->InitNames();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WhoAmIDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(213),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_CHOOSE_START_DATE:

        CleanupChildren();
        appState = startdate_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)StartDateDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hSuppInst,
                     MAKEINTRESOURCE(214),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_SHOW_STORE:

        CleanupChildren();
        appState = store_state;
#if __BORLANDC__ >= 0x500
        // With BC5, splitting this assignment changes which dialog
        // keeps the call shared by the welcome and store cases.
        nonModalDlgProcInst = MakeProcInstance((FARPROC)StoreDlgProc, Main::hInstance);
#else
        nonModalDlgProcInst = MakeProcInstance((FARPROC)StoreDlgProc,
                                               Main::hInstance);
#endif
        CreateDialogParam(Main::hSuppInst,
                          MAKEINTRESOURCE(215),
                          hWnd,
                          nonModalDlgProcInst,
                          firstShop);
        return 0;
    case OTM_SHOW_TRAIL:

        CleanupChildren();
        appState = travel_state;
        firstShop = 0;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)TravelDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(216),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_START_HUNT:

        appState = hunt_state;
        CleanupChildren();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)HuntDlgProc,
                                               Main::hInstance);
        hDlg = CreateDialogParam(Main::hInstance,
                                 MAKEINTRESOURCE(DLG_HUNT),
                                 hWnd,
                                 nonModalDlgProcInst,
                                 appState != travel_state);
        if (hDlg)
            PostMessage(hDlg, OTM_START_HUNT, 0, 0);
        return 0;
    case OTM_HUNT_RESULTS:
        // The results dialog distinguishes what the party carried back
        // from what actually fits in the wagon.
#if __BORLANDC__ >= 0x500
        HuntResultsInfo *hr;
        hr = (HuntResultsInfo *)lParam;
#else
        HuntResultsInfo *hr = (HuntResultsInfo *)lParam;
#endif
        hr->poundsCarriedBack = hr->poundsShot;
        if (Game::usergame->PeopleCount() > 1 && hr->poundsCarriedBack > kHuntLimit)
            hr->poundsCarriedBack = kHuntLimit;
        else if (Game::usergame->PeopleCount() == 1 && hr->poundsCarriedBack > kSoloHuntLimit)
            hr->poundsCarriedBack = kSoloHuntLimit;
        if (hr->poundsCarriedBack + Game::usergame->GetTotalFood() > 2000)
            // Leave the existing provisions in place.
            hr->poundsAccumulated = 2000 - Game::usergame->GetTotalFood();
        else
            hr->poundsAccumulated = hr->poundsCarriedBack;

        DLGPROC thisDlgProcInstance;
        thisDlgProcInstance = MakeProcInstance((FARPROC)HuntResultsDlgProc,
                                               Main::hInstance);
        DialogBoxParam(Main::hInstance, MAKEINTRESOURCE(DLG_HUNT_RESULTS), hWnd,
                       thisDlgProcInstance, (LPARAM)hr);
        FreeProcInstance(thisDlgProcInstance);

        Game::usergame->SetBullets(Game::usergame->GetBullets() - hr->bulletsUsed);
        Game::usergame->SetPerishableFood(Game::usergame->GetPerishableFood() +
                                          hr->poundsAccumulated);

        if (hr->poundsShot > 0)
            Game::usergame->SetLastHunt(Game::usergame->GetTotalMiles());

        // The results dialog can change the game inventory.
        // Build the message afterwards so it describes the food
        // actually kept by the party.
        BuildHuntResultsMsg(hr);

        appState = travel_state;
        return 0;
    case OTM_START_RAFTING:

        CleanupChildren();
        appState = raft_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)RaftDlgProc,
                                               Main::hInstance);
        hDlg = CreateDialog(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_RAFT),
            hWnd,
            nonModalDlgProcInst);
        if (hDlg)
            PostMessage(hDlg, OTM_START_RAFTING, 0, 0);
        return 0;
    case OTM_RAFTING_FINISHED:

        if (Game::usergame->PeopleCount() > 0)
            PostMessage(hWnd, OTM_ARRIVE_IN_VALLEY, 0, 0);
        else
            PostMessage(hWnd, OTM_SHOW_DEATH, 0, 0);
        return 0;
    case OTM_JOURNAL_SETFOCUS:

        appState = edit_state;
        hEditBox = wParam;
        return 0;
    case OTM_JOURNAL_KILLFOCUS:

        appState = travel_state;
        hEditBox = 0;
        return 0;
    case OTM_ARRIVE_IN_VALLEY:
        // Use the same modeless creation path as the score screen.
        CleanupChildren();
        appState = willvall_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WillVallDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(219),
                     hWnd,
                     nonModalDlgProcInst);
#ifdef OTWIN_GROUPED
        return 0;
#else
        break;
#endif
    case OTM_SHOW_VALLEY_SUMMARY:

        CleanupChildren();
        appState = score_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)ScoreDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(220),
                     hWnd,
                     nonModalDlgProcInst);
#ifdef OTWIN_GROUPED
        return 0;
#else
        break;
#endif
    case OTM_SHOW_DEATH:
        // The death dialog receives the previous application state.
        CleanupChildren();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)DeathDlgProc,
                                               Main::hInstance);
        CreateDialogParam(Main::hInstance,
                          MAKEINTRESOURCE(221),
                          hWnd,
                          nonModalDlgProcInst,
                          appState);
        appState = death_state;
        return 0;
    default:

        return DefWindowProc(hWnd, iMessage, wParam, lParam);
    }
#ifndef OTWIN_GROUPED
    return 0;
#endif
}

// Prepare the window and its resources before showing the splash.
// Window messages can arrive as soon as the frame exists, so its
// state and child handles need initial values first.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
MainWindow::MainWindow()
{

    // The wait cursor stays active through the opening display.
    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

    // The title screen has not been created yet.
    appState = no_state;

    // The frame can exist without a modeless child.
    Main::hNonModalDlg = 0;

    // Edit commands acquire their target when the journal gets focus.
    hEditBox = 0;

    // Several dialogs load their templates from the support DLL.
    // Their procedures still belong to the executable.
    Main::hSuppInst = LoadLibrary("oregonsp.dll");
    if (Main::hSuppInst < HINSTANCE_ERROR)
        FatalAppExit(0, OT_TEXT_LIBRARY_LOAD);

    // The first word in RCDATA resource 200 identifies the CD edition.
    // Copy it before releasing the resource.
    HRSRC hResource = FindResource(Main::hSuppInst, MAKEINTRESOURCE(200), RT_RCDATA);
    if (!hResource)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

    HGLOBAL hGlobal = LoadResource(Main::hSuppInst, hResource);
    if (!hGlobal)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

#if __BORLANDC__ >= 0x500
// LockResource returns a far pointer. BC5 tests both words in 386 mode.
#pragma option -3
#endif
    int *temp_ptr;
    temp_ptr = (int *)LockResource(hGlobal);
    if (!temp_ptr)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

    Main::cdROMversion = *temp_ptr;
    UnlockResource(hGlobal);
    FreeResource(hGlobal);

    // The display mode determines which palette entries are reserved.
    CreateMainWindow();
    CheckVideoMode();
    InitPalette();
    LoadSplash();
    LoadFrame();
    CreateBrushes();

    // Show can dispatch a paint message immediately.
    showSplash = 1;
    Show(Main::nCmdShow);
    DrawMenuBar(hWnd);
    appState = splash_state;

    SetupFonts();
    SetupGameConfig();

    // Two settings control the opening sequence.
    //
    //     Resource 200              Chooses the edition.
    //     Game Configuration        Supplies the Music preference.
    //
    // The preference applies to both editions. When enabled, the CD
    // opens the waveform through MCI. The other branch names a MIDI
    // file. The four MIDI entry points in the CD executable return
    // immediately, even though these calls are still present.
    //
    // The splash lifetime is controlled by the frame timer. Paint
    // starts it when drawing the splash, and WM_TIMER posts a request
    // for the title window. Minimizing the frame cancels the timer.
    // Restoring it posts the same request from WM_SIZE.
    //
    // Both paths close the device selected here.

    if (Main::musicOn) {
        if (Main::cdROMversion) {
            OpenMCI(hWnd, "logo.wav");
            PlayMCI();
        } else {
            OpenMidi(hWnd, "logo.mid");
            PlayMidi(0);
        }
    }

    // These shortcuts belong to the frame until a dialog replaces them.
    Main::hAccelerators = LoadAccelerators(Main::hInstance, "OTHOTKEYS");

    // Create the journey record before the message loop starts.
    InitGameData();

}

// Release the resources owned by the main window. Its children
// have already been cleaned up by WM_DESTROY. A splash bitmap
// can still exist if the timer did not finish.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
MainWindow::~MainWindow()
{
    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

    FreeLibrary(Main::hSuppInst);

    DeleteObject(Main::hFont);
    DeleteObject(Main::hSmallFont);
    if (Main::hBackBrush)
        DeleteObject(Main::hBackBrush);
    if (Main::hEditBrush)
        DeleteObject(Main::hEditBrush);
    if (Main::hPal)
        DeleteObject(Main::hPal);

#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
    if (splash)
        delete splash;
    // Release the party, landmark, grave and event data after the splash.
    CleanupGameData();

#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
    SetCursor(LoadCursor(0, IDC_ARROW));
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
}

#ifdef OTWIN_GROUPED
#include "wndpaint.inl"
#endif
