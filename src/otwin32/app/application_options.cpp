#include "main.h"
#include "oregon.h"
#include "application_runtime_lifecycle.h"
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

#pragma intrinsic(strcmp, memset, memcpy, strcpy)
#pragma comment(lib, "winmm.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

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
    _strlwr(valStr);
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
    _strlwr(valStr);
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

// OREGON.CPP lines 2164-2240 save the menu changes to OREGON.INI.
void MainWindow::ToggleMusic()
{
    char setting[4];

    if (Main::musicOn != 0) {
        strcpy(setting, "off");
        Main::musicOn = 0;
        if (IsWindow(Main::hNonModalDlg) != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    0x046b,
                    0,
                    0);
            }
        }
    } else {
        strcpy(setting, "on");
        Main::musicOn = 1;
        if (IsWindow(Main::hNonModalDlg) != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    0x046a,
                    0,
                    0);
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
    char setting[4];

    if (Main::soundOn != 0) {
        strcpy(setting, "off");
        Main::soundOn = 0;
        if (Main::hNonModalDlg != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    0x0469,
                    0,
                    0);
            }
        }
        sndPlaySoundA(0, 0);
    } else {
        strcpy(setting, "on");
        Main::soundOn = 1;
        if (Main::hNonModalDlg != 0) {
            if (IsIconic(hWnd) == 0) {
                PostMessageA(
                    Main::hNonModalDlg,
                    0x0468,
                    0,
                    0);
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

#pragma optimize("", on)
