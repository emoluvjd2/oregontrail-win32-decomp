// OREGON.CPP, lines 2064-2156.
#include "window.h"
#include <string.h>

// Read the initial settings once, before the title dialog opens.
// The toggle commands save subsequent changes to the same section.
// The text keys and fallback values below are those in the CD build.

void MainWindow::SetupGameConfig()
{
    char valStr[10];
    char section[] = "Game Configuration";
    HMENU hMenu;
    char menuStr[25];

    // The two timers have independent defaults.
    Main::simSpeed = GetPrivateProfileInt(section, "simulation speed", 4,
                                          Main::iniFileName);

    Main::huntTime = GetPrivateProfileInt(section, "hunt time", 60,
                                          Main::iniFileName);

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "Sound", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    strlwr(valStr);
    if (!strcmp(valStr, "on"))
        Main::soundOn = 1;
    else
        Main::soundOn = 0;

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "Music", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    strlwr(valStr);
    if (!strcmp(valStr, "on"))
        Main::musicOn = 1;
    else
        Main::musicOn = 0;

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "List of Legends", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    if (!strcmp(valStr, "on")) {
        Main::enableLegends = 1;

        // Persist the default when this key was absent.
        WritePrivateProfileString(section, "List of Legends", valStr,
                                  Main::iniFileName);

    } else
        Main::enableLegends = 0;


    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "GraveSites", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    if (!strcmp(valStr, "on")) {
        Main::enableEpitaphs = 1;

        // The graves option uses the same case-sensitive comparison.
        WritePrivateProfileString(section, "GraveSites", valStr,
                                  Main::iniFileName);
    } else
        Main::enableEpitaphs = 0;

    // Synchronize the Game submenu with the saved options.

    hMenu = GetSubMenu(GetMenu(hWnd), 2);
    memset(menuStr, 0, sizeof menuStr);

    // The two sound options accept any capitalization of "on". The
    // other two string keys require the exact lower-case spelling.
    //
    // Key               Missing value     Visible effect when off
    // Sound             on                Sound unchecked
    // Music             on                Music unchecked
    // List of Legends   on                Clear List removed
    // GraveSites        on                No change to this menu
    //
    // Removing Clear List changes the positions of later commands.
    // Windows finds the remaining items by command ID.

    // Both Windows builds clear menuStr here. Neither reads it again.
    // The CD line table skips from the clear at 2125 to the first
    // check at 2143. It gives no text for the intervening lines.

    if (!Main::soundOn)
        CheckMenuItem(hMenu, IDM_SOUND, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, IDM_SOUND, MF_CHECKED);

    if (!Main::musicOn)
        CheckMenuItem(hMenu, IDM_MUSIC, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, IDM_MUSIC, MF_CHECKED);

    // When the list is disabled the player cannot clear it here.
    if (!Main::enableLegends)
        DeleteMenu(hMenu, IDM_CLEARLIST, MF_BYCOMMAND);
}
