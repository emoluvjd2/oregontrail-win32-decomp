// OREGON.CPP, lines 2295-2350. Find the previous instance or start a game.
#include "main.h"
#include "app_directory.h"
#define WINVER 0x030a
#define STRICT
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../audio/mci_device.h"
#include <string.h>
#include "application_runtime_lifecycle.h"
#include "video_mode.h"

int ScreenMode::video_256;

// Win95 passes 80 to GetModuleFileName and leaves room for a terminator.
char AppLocation::exe_path[81];

// Only the wave device uses dwBufferSeconds.
MCI_GENERIC_PARMS MCIWaveParams::mci_gen;
MCI_PLAY_PARMS MediaPlayData::mci_play;
MCI_STATUS_PARMS MCIWaveParams::mci_status;
MCI_WAVE_OPEN_PARMS MCIWaveParams::mci_open;
MCI_GENERIC_PARMS MciChannel::midi_gen;
MCI_PLAY_PARMS MediaPlayData::midi_play;
MCI_STATUS_PARMS MciChannel::midi_status;
MCI_OPEN_PARMS MciChannel::midi_open;
int SoundState::midi_playing;
int MciSupport::midi_available;
WNDENUMPROC find_prev_wndi;
HWND prev_wnd;

// Stop at the first top-level window owned by the previous instance.
BOOL CALLBACK find_prev_wnd(HWND wnd, LPARAM lParam)
{
    if (GetParent(wnd) == 0 && GetWindowLongA(wnd, GWL_HINSTANCE) == lParam) {
        prev_wnd = wnd;
        return FALSE;
    }
    return TRUE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpszCmdLine, int nCmdShow)
{
    if (hPrevInstance != 0) {
        find_prev_wndi = find_prev_wnd;
        EnumWindows(find_prev_wnd, (LPARAM)hPrevInstance);
        HWND owner = prev_wnd;
        if (owner == 0) {
            return 0;
        }

        prev_wnd = GetLastActivePopup(owner);
        ShowWindow(prev_wnd, SW_SHOWNORMAL);
        SetActiveWindow(prev_wnd);
        return 0;
    }

    Main::hInstance = hInstance;
    Main::hPrevInstance = hPrevInstance;
    Main::nCmdShow = nCmdShow;

    char* directory = AppLocation::exe_path;
    GetModuleFileNameA(hInstance, directory, sizeof(AppLocation::exe_path) - 1);

    // Keep the trailing separator for Help, wave and MIDI file lookups.
    for (int i = strlen(directory); i > 0; --i) {
        if (directory[i] == '\\') {
            directory[i + 1] = '\0';
            break;
        }
    }

    char* help_path = new char[strlen(directory) + sizeof("oregon.hlp")];
    Main::helpFilePath = help_path;
    strcpy(help_path, directory);
    strcat(help_path, "oregon.hlp");

    // Destruction releases the application resources after the message loop.
    MainWindow MainWnd;
    return Main::MessageLoop();
}
