// OREGON.CPP, lines 731-1020. Main window checks and initialization.
#include "window.h"
#include "log.h"
#include "gamevars.h"
#include "app/display_mode.h"
// Help topics follow the current screen, even when a dialog has focus.

// CallHelp uses doubleword assignments even after the preceding dialog code.
#pragma option -3
void MainWindow::CallHelp()
{
    unsigned long topic;

    // Rafting and the end screens all open the first help topic.
    if (appState == title_state)
        topic = 0x401;
    else if (appState == whoami_state)
        topic = 0x402;
    else if (appState == travel_state)
        topic = 0x405;
    else if (appState == hunt_state)
        topic = 0x1003;
#if __BORLANDC__ >= 0x500
    else if (appState == raft_state) {
        topic = 1;
        goto showTopic;
    }
#else
    else if (appState == raft_state)
        topic = 1;
#endif
    else if (appState == edit_state)
        topic = 0x141c;
#if __BORLANDC__ >= 0x500
    else if (appState == willvall_state) {
        topic = 1;
        goto showTopic;
    }
#else
    else if (appState == willvall_state)
        topic = 1;
#endif
#if __BORLANDC__ >= 0x500
    else if (appState == score_state) {
        topic = 1;
        goto showTopic;
    }
#else
    else if (appState == score_state)
        topic = 1;
#endif
    else if (appState == death_state)
        topic = 1;
    else
        topic = 1;
#if __BORLANDC__ >= 0x500
    // Without the explicit jumps BC5 merges the three topic assignments.
showTopic:
#endif

    WinHelp(hWnd, "oregon.hlp", HELP_CONTEXT, topic);
}

#pragma option -2
// Only a trip with pending changes needs a save prompt.

int MainWindow::CheckGameSave()
{
    // A cancelled save prompt keeps the game open.

    int retval;
    int finishExit = 1;
    DLGPROC dlgProcInst;

    if (appState == travel_state && Main::newGameData) {

        dlgProcInst = MakeProcInstance((FARPROC)CheckGameSaveDlgProc,
                                      Main::hInstance);
        retval = DialogBox(Main::hInstance,
                           MAKEINTRESOURCE(DLG_CHECK_SAVE_GAME),
                           hWnd,
                           dlgProcInst);
        FreeProcInstance(dlgProcInst);
        if (retval == BTN_YES) {
            // Save and discard both clear the pending change.
            SaveGame(hWnd);
            Main::newGameData = 0;
#if __BORLANDC__ >= 0x500
            // Keep BC5 from merging the two stores to newGameData.
            goto done;
#endif
        } else if (retval == BTN_NO) {

            Main::newGameData = 0;
        } else {

            finishExit = 0;
        }
    }
#if __BORLANDC__ >= 0x500
done:
#endif
    return finishExit;
}

// Retain the separate return paths for the journal and score checks.
#if __BORLANDC__ >= 0x500
#pragma option -x
#endif
// OREGON.CPP, lines 798-820. Both choices clear the journal change flag.
// Return 1 only when the player asked to export.
int MainWindow::CheckLogSave()
{

    // The journal belongs to the completed trip. After this choice
    // the next trip starts with a clean change flag even when the
    // player declined to export the entries.

    if (Main::newLogData) {
        if (MessageBox(hWnd, OT_TEXT_SAVE_JOURNAL,
                       "Game Over", MB_YESNO) == IDYES) {
            ExportLog(hWnd);
            Main::newLogData = 0;
            return 1;
        } else {

            Main::newLogData = 0;
            return 0;
        }
    } else

        return 0;

}

// Only arrival in the Willamette Valley qualifies for the score screen.
// OREGON.CPP, lines 825-831.

int MainWindow::CheckScore()
{
    if (appState == willvall_state)
        return 1;
    else
        return 0;
}

#pragma option -3
#if __BORLANDC__ >= 0x500
#pragma option -x-
#endif

// Palette cycling requires both an eight-bit mode and a palette device.
void MainWindow::CheckVideoMode()
{
    HDC tempDC;
    int devcaps;

    DisplayMode::video_256 = 1;

    tempDC = GetDC(hWnd);
    devcaps = GetDeviceCaps(tempDC, BITSPIXEL);
    if (devcaps != 8)
        DisplayMode::video_256 = 0;
    else {
        devcaps = GetDeviceCaps(tempDC, RASTERCAPS);
        if (!(devcaps & RC_PALETTE))
            DisplayMode::video_256 = 0;
    }
    ReleaseDC(hWnd, tempDC);

    // InitPalette uses this flag to reserve the animated colors.
    // CreateBrushes uses it to decide whether to ask Windows for
    // the nearest available color for the window background.

}

#pragma option -2

// Offer to save the journal after a death or final score.
void MainWindow::CleanupChildren()
{
    if (appState == death_state ||
        appState == score_state)
        CheckLogSave();

    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));
    if (IsWindow(Main::hNonModalDlg)) {
        DestroyWindow(Main::hNonModalDlg);
        Main::hNonModalDlg = 0;
        FreeProcInstance(nonModalDlgProcInst);
    }
}

// A palette-relative brush keeps the background color distinct from
// the solid white used for the text editor.
#pragma option -3
void MainWindow::CreateBrushes()
{
    HDC hDC;

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    if (DisplayMode::video_256)
        Main::hBackBrush = CreateSolidBrush(0x02000000L | 0x88f4fcL);
    else
        Main::hBackBrush = CreateSolidBrush(GetNearestColor(hDC, 0x88f4fcL));
    Main::hEditBrush = CreateSolidBrush(0xffffffL);
    ReleaseDC(hWnd, hDC);
}

// OREGON.CPP, lines 900-940.
// The CD pushes the window style as a double word.

void MainWindow::CreateMainWindow()
{
    int wndWidth, wndHeight;
    tagRECT rect;

    // The previous instance owns the class when it is still open.
    if (!registered && !Main::hPrevInstance) {
        Register();
        registered = 1;
    }

    // Allow space for the menu, caption and both borders around
    // the 640 by 440 client area.
    wndWidth = 2 * GetSystemMetrics(SM_CXBORDER)
             + 640;
    wndHeight = GetSystemMetrics(SM_CYCAPTION)
              + GetSystemMetrics(SM_CYMENU)
              + 2 * GetSystemMetrics(SM_CYBORDER) + 440;

    rect.left = 0;
    rect.top = 0;
    rect.right = wndWidth;
    rect.bottom = wndHeight;
    GetLastDlgLoc("Oregon Trail Window", &rect);

    // WndProc stores this pointer on receipt of WM_CREATE.
    hWnd = CreateWindow(szClassName,
                        "The Oregon Trail",
                        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                        rect.left,
                        rect.top,
                        wndWidth,
                        wndHeight,
                        0, 0,
                        Main::hInstance,
                        this);

    if (!hWnd)
        FatalAppExit(0, OT_TEXT_MAIN_WINDOW);

}

#pragma option -2

// OREGON.CPP, lines 945-1020.
int MainWindow::InitPalette()
{
    // The embedded resource has a file header ahead of its palette.
    struct PalRes {
        char header[20];
        unsigned int version, numEntries;
        PALETTEENTRY palEntry[256];
    };
    PalRes *palRes;

    int i;
    HDC hDC;
    HRSRC hResource;
    HGLOBAL hGlobal;

    HGLOBAL hLogPal;
    LOGPALETTE *logPal;

    // Resource 600, type 2008, supplies the original RGB values.
    hResource = FindResource(Main::hInstance, MAKEINTRESOURCE(600), MAKEINTRESOURCE(2008));
    if (!hResource)
        return 0;

    hGlobal = LoadResource(Main::hInstance, hResource);
    if (!hGlobal)
        return 0;

    palRes = (PalRes *)LockResource(hGlobal);
#pragma option -3
    hLogPal = GlobalAlloc(GMEM_MOVEABLE, sizeof(LOGPALETTE) + 256 * sizeof(PALETTEENTRY));
    if (!hLogPal) {
        UnlockResource(hGlobal);
        FreeResource(hGlobal);
        return 0;
    }
    logPal = (LOGPALETTE *)GlobalLock(hLogPal);

    logPal->palVersion = 0x300;
    logPal->palNumEntries = palRes->numEntries;

    for (i = 0; i < palRes->numEntries; ++i) {
        logPal->palPalEntry[i].peRed   = palRes->palEntry[i].peRed;
        logPal->palPalEntry[i].peGreen = palRes->palEntry[i].peGreen;
        logPal->palPalEntry[i].peBlue  = palRes->palEntry[i].peBlue;
        logPal->palPalEntry[i].peFlags = 0;
    }

    UnlockResource(hGlobal);
    FreeResource(hGlobal);

    // Keep animated colors distinct even when their RGB values coincide.
    if (DisplayMode::video_256) {
        for (i = clr_water_cycle; i < clr_water_cycle + num_water_colors; ++i)
            logPal->palPalEntry[i].peFlags = PC_RESERVED | PC_NOCOLLAPSE;

        for (i = clr_fire_cycle; i < clr_fire_cycle + num_fire_colors; ++i)
            logPal->palPalEntry[i].peFlags = PC_RESERVED | PC_NOCOLLAPSE;

        logPal->palPalEntry[clr_sky].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
        logPal->palPalEntry[clr_ground].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
    }

    Main::hPal = CreatePalette(logPal);
    UnrealizeObject(Main::hPal);

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    ReleaseDC(hWnd, hDC);

    // CreatePalette has copied the entries.
    GlobalUnlock(hLogPal);
    GlobalFree(hLogPal);

    return 1;
}
