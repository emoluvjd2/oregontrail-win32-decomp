// OREGON.CPP, lines 2164-2240.
#include "window.h"
#include <mmsystem.h>
#include <string.h>

// ProcessGameMenu routes the two audio commands here through
// ToggleMusic and ToggleSound. Each caller has saved the new value
// before asking Windows to update the check mark.

void MainWindow::ToggleItem(int itemID, int insLoc)
{
    HMENU hMenu;

    // The Game menu is the third top-level item.

    hMenu = GetSubMenu(GetMenu(hWnd), 2);

    // The command ID determines which item Windows checks.
    // insLoc survives in the Win16 parameter list and in both calls.
    //
    // Caller        itemID       insLoc    Window notification
    // ToggleMusic   IDM_MUSIC       2      WM_USER + 106 or 107
    // ToggleSound   IDM_SOUND       3      WM_USER + 104 or 105
    //
    // The first message in each pair turns playback on. The second
    // turns it off. A minimized window receives neither notification,
    // but the saved value and menu check still change.

    // Neither Windows version reads insLoc. The Win16 line table
    // resumes at the check below. It cannot tell us whether an older
    // version once inserted an item by position.
    // Toggle the existing check independently of the audio device.

    if (GetMenuState(hMenu, itemID, MF_BYCOMMAND) & MF_CHECKED)
        CheckMenuItem(hMenu, itemID, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, itemID, MF_CHECKED);

    DrawMenuBar(hWnd);
}


// Notify the active dialog unless the main window is minimized.
// Always save the music preference, even if the dialog has closed.
void MainWindow::ToggleMusic()
{
    char setting[4];

    if (Main::musicOn) {
        strcpy(setting, "off");
        Main::musicOn = 0;
        if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 107, 0, 0);
    } else {
        strcpy(setting, "on");
        Main::musicOn = 1;
        if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 106, 0, 0);
    }
    WritePrivateProfileString("Game Configuration", "Music", setting, Main::iniFileName);

    ToggleItem(IDM_MUSIC, 2);
}

// Win16 passes a null sound name in two words. The notification
// lParam is a single 32-bit argument.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
// Turning sound off also stops the wave file currently playing.
void MainWindow::ToggleSound()
{
    char setting[4];

    if (Main::soundOn) {
        strcpy(setting, "off");
        Main::soundOn = 0;
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
        if (Main::hNonModalDlg && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 105, 0, 0);
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
        sndPlaySound(0, 0);
    } else {
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
        strcpy(setting, "on");
        Main::soundOn = 1;
        if (Main::hNonModalDlg && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 104, 0, 0);
    }
    WritePrivateProfileString("Game Configuration", "Sound", setting, Main::iniFileName);
    ToggleItem(IDM_SOUND, 3);
}
