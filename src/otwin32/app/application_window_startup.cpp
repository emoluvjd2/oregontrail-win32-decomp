#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include "main.h"
#include "application_runtime_lifecycle.h"
#include "../audio/playback.h"
#include <windows.h>

void InitGameData();

#include "window_show.inl"

// Read the edition flag from the resource DLL before creating the window.
// Show the splash screen while the remaining game data loads.
MainWindow::MainWindow()
{
    Main::working = 1;
    SetCursor(LoadCursorA(0, IDC_WAIT));

    appState = kNoState;
    Main::hNonModalDlg = 0;
    hEditBox = 0;

    Main::hSuppInst = LoadLibraryA("oregon32.dll");
    if (Main::hSuppInst < (HINSTANCE)HINSTANCE_ERROR) {
        FatalAppExitA(0, OT_TEXT_LIBRARY_LOAD);
    }

    // Resource 200 is an integer flag in the companion DLL. The same
    // startup sequence handles both the CD and MIDI editions.
    HRSRC hResource = FindResourceA(
        Main::hSuppInst,
        MAKEINTRESOURCE(0xc8),
        RT_RCDATA);
    if (hResource == 0) {
        FatalAppExitA(0, OT_TEXT_RESOURCE_ACCESS);
    }
    HGLOBAL hGlobal = LoadResource(Main::hSuppInst, hResource);
    if (hGlobal == 0) {
        FatalAppExitA(0, OT_TEXT_RESOURCE_ACCESS);
    }
    const int* temp_ptr = static_cast<const int*>(LockResource(hGlobal));
    if (temp_ptr == 0) {
        FatalAppExitA(0, OT_TEXT_RESOURCE_ACCESS);
    }
    Main::cdROMversion = *temp_ptr;
    FreeResource(hGlobal);

    CreateMainWindow();
    CheckVideoMode();
    InitPalette();
    LoadSplash();
    LoadFrame();
    CreateBrushes();

    // Expose the splash only after its palette, frame and brushes are
    // ready. Painting can begin as soon as Show makes the window visible.
    showSplash = 1;
    Show(Main::nCmdShow);
    DrawMenuBar(hWnd);
    appState = kSplashState;
    SetupFonts();
    SetupGameConfig();

    // The saved music setting applies to the logo too. The CD provides
    // a recording where the other edition uses a MIDI sequence.
    if (Main::musicOn != 0) {
        if (Main::cdROMversion != 0) {
            OpenMCI(
                hWnd,
                "logo.wav");
            PlayMCI();
        } else {
            OpenMidi(
                hWnd,
                "logo.mid");
            PlayMidi(0);
        }
    }

    Main::hAccelerators = LoadAcceleratorsA(Main::hInstance, "OTHOTKEYS");
    InitGameData();
}
