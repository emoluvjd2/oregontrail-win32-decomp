// OREGON.CPP. Apply display and sound options and dispatch window messages.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "main.h"
#include "application_runtime_lifecycle.h"
#include "oregon.h"
#include "application_messages.h"

char fontWarning[] = OT_TEXT_FONT_WARNING;

// OREGON.CPP, lines 2021-2056.
// Create both sizes of MS Sans Serif. Warn if Windows supplies a main
// font whose measured height differs from the expected 20 pixels.
void MainWindow::SetupFonts()
{
    LOGFONTA logFont;
    TEXTMETRICA tm;
    HDC tempDC;

    logFont.lfHeight = 20;
    logFont.lfWidth = 16;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfItalic = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = ANSI_CHARSET;
    logFont.lfWeight = FW_SEMIBOLD;
    logFont.lfOutPrecision = OUT_RASTER_PRECIS;
    logFont.lfClipPrecision = CLIP_EMBEDDED;
    logFont.lfQuality = PROOF_QUALITY;
    logFont.lfPitchAndFamily = FF_SWISS;
    strncpy(
        logFont.lfFaceName,
        "MS Sans Serif",
        LF_FACESIZE - 1);

    Main::hFont = CreateFontIndirectA(&logFont);
    logFont.lfHeight = 16;
    logFont.lfWidth = 10;
    logFont.lfWeight = FW_MEDIUM;
    Main::hSmallFont = CreateFontIndirectA(&logFont);

    tempDC = GetDC(hWnd);
    SelectObject(tempDC, Main::hFont);
    GetTextMetricsA(tempDC, &tm);

    if (tm.tmHeight != 20) {
        MessageBoxA(
            0,
            fontWarning,
            "Font Error",
            MB_OK | MB_ICONEXCLAMATION);
    }

    ReleaseDC(hWnd, tempDC);
}

// OREGON.CPP, lines 2064-2156.
void MainWindow::SetupGameConfig()
{
    char valStr[10];
    char section[sizeof("Game Configuration")];
    char menuStr[25];
    HMENU hMenu;

    memcpy(section, "Game Configuration", sizeof(section));
    Main::simSpeed = GetPrivateProfileIntA(
        section,
        "simulation speed",
        4,
        Main::iniFileName);
    Main::huntTime = GetPrivateProfileIntA(
        section,
        "hunt time",
        60,
        Main::iniFileName);

    memset(valStr, 0, sizeof(valStr));
    GetPrivateProfileStringA(
        section,
        "Sound",
        "on",
        valStr,
        9,
        Main::iniFileName);
    strlwr(valStr);
    if (strcmp(valStr, "on") == 0) {
        Main::soundOn = 1;
    } else {
        Main::soundOn = 0;
    }

    memset(valStr, 0, sizeof(valStr));
    GetPrivateProfileStringA(
        section,
        "Music",
        "on",
        valStr,
        9,
        Main::iniFileName);
    strlwr(valStr);
    if (strcmp(valStr, "on") == 0) {
        Main::musicOn = 1;
    } else {
        Main::musicOn = 0;
    }

    memset(valStr, 0, sizeof(valStr));
    GetPrivateProfileStringA(
        section,
        "List of Legends",
        "on",
        valStr,
        9,
        Main::iniFileName);
    if (strcmp(valStr, "on") == 0) {
        Main::enableLegends = 1;
        WritePrivateProfileStringA(
            section,
            "List of Legends",
            valStr,
            Main::iniFileName);
    } else {
        Main::enableLegends = 0;
    }

    memset(valStr, 0, sizeof(valStr));
    GetPrivateProfileStringA(
        section,
        "GraveSites",
        "on",
        valStr,
        9,
        Main::iniFileName);
    if (strcmp(valStr, "on") == 0) {
        Main::enableEpitaphs = 1;
        WritePrivateProfileStringA(
            section,
            "GraveSites",
            valStr,
            Main::iniFileName);
    } else {
        Main::enableEpitaphs = 0;
    }

    hMenu = GetSubMenu(GetMenu(hWnd), 2);
    // The Win16 and Win32 option initializers both clear this menu buffer.
    memset(menuStr, 0, sizeof(menuStr));

    if (Main::soundOn == 0) {
        CheckMenuItem(hMenu, IDM_SOUND, MF_UNCHECKED);
    } else {
        CheckMenuItem(hMenu, IDM_SOUND, MF_CHECKED);
    }
    if (Main::musicOn == 0) {
        CheckMenuItem(hMenu, IDM_MUSIC, MF_UNCHECKED);
    } else {
        CheckMenuItem(hMenu, IDM_MUSIC, MF_CHECKED);
    }
    if (Main::enableLegends == 0) {
        DeleteMenu(hMenu, IDM_CLEARLIST, MF_BYCOMMAND);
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

// OREGON.CPP lines 2164-2240 save the menu changes to OREGON.INI.
void MainWindow::ToggleMusic()
{
    char setting[4];

    if (Main::musicOn != 0) {
        strcpy(setting, "off");
        Main::musicOn = 0;
        if (IsWindow(Main::hNonModalDlg) != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(Main::hNonModalDlg, OTM_CLOSE_AUDIO, 0, 0);
            }
        }
    } else {
        strcpy(setting, "on");
        Main::musicOn = 1;
        if (IsWindow(Main::hNonModalDlg) != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(Main::hNonModalDlg, OTM_RESUME, 0, 0);
            }
        }
    }

    WritePrivateProfileStringA(
        "Game Configuration",
        "Music",
        setting,
        Main::iniFileName);
    ToggleItem(IDM_MUSIC, 2);
}

// Save the sound preference and update its menu check mark. Notify the
// modeless dialog only while the main window is not minimized.
void MainWindow::ToggleSound()
{
    const UINT OTM_SOUND_ON = WM_USER + 104;
    char setting[4];

    if (Main::soundOn != 0) {
        strcpy(setting, "off");
        Main::soundOn = 0;
        if (Main::hNonModalDlg != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(Main::hNonModalDlg, OTM_SOUND_OFF, 0, 0);
            }
        }
        sndPlaySoundA(0, 0);
    } else {
        strcpy(setting, "on");
        Main::soundOn = 1;
        if (Main::hNonModalDlg != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(Main::hNonModalDlg, OTM_SOUND_ON, 0, 0);
            }
        }
    }

    WritePrivateProfileStringA(
        "Game Configuration",
        "Sound",
        setting,
        Main::iniFileName);
    ToggleItem(IDM_SOUND, 3);
}

static inline Window* GetPointer(HWND hWnd)
{
    return (Window*)GetWindowLongA(hWnd, 0);
}

static inline void SetPointer(HWND hWnd, Window* pWindow)
{
    SetWindowLongA(hWnd, 0, (LONG)pWindow);
}

// OREGON.CPP, lines 2249-2285.
// WM_CREATE supplies the Window object. Store it for later messages
// and let Windows handle messages that arrive before creation.
LRESULT CALLBACK WndProc(HWND hWnd, UINT iMessage, WPARAM wParam, LPARAM lParam)
{
    Window* pWindow = GetPointer(hWnd);
    if (pWindow == 0) {
        if (iMessage == WM_CREATE) {
            LPCREATESTRUCT lpcs = (LPCREATESTRUCT)lParam;
            pWindow = static_cast<Window*>(lpcs->lpCreateParams);
            SetPointer(hWnd, pWindow);
            return pWindow->LocalWndProc(iMessage, wParam, lParam);
        }
        return DefWindowProcA(hWnd, iMessage, wParam, lParam);
    }
    return pWindow->LocalWndProc(iMessage, wParam, lParam);
}
