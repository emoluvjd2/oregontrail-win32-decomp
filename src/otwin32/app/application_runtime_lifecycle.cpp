#include "main.h"
// Main window palette brushes, resource names and destruction.

#include "application_runtime_lifecycle.h"
#include <windows.h>
#include "video_mode.h"

void CleanupGameData();

// Use the palette background color in 256-color mode and the nearest
// available shade otherwise. Edit fields always get a white brush.
void MainWindow::CreateBrushes()
{
    MainWindow* runtime = this;
    void* dc = GetDC(runtime->hWnd);
    SelectPalette(dc, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(dc);

    if (ScreenMode::video_256 != 0) {
        Main::hBackBrush =
            CreateSolidBrush(0x0288f4fcul);
    } else {
        Main::hBackBrush =
            CreateSolidBrush(GetNearestColor(dc, 0x0088f4fcul));
    }
    Main::hEditBrush = CreateSolidBrush(0x00fffffful);
    ReleaseDC(runtime->hWnd, dc);
}

// Release the resource DLL, drawing objects and splash image before
// tearing down the game data.
MainWindow::~MainWindow()
{
    Main::working = 1;
    SetCursor(LoadCursorA(0, IDC_WAIT));

    FreeLibrary(Main::hSuppInst);
    DeleteObject(Main::hFont);
    DeleteObject(Main::hSmallFont);
    if (Main::hBackBrush != 0) {
        DeleteObject(Main::hBackBrush);
    }
    if (Main::hEditBrush != 0) {
        DeleteObject(Main::hEditBrush);
    }
    if (Main::hPal != 0) {
        DeleteObject(Main::hPal);
    }

    if (splash != 0) {
        delete splash;
    }

    CleanupGameData();
    SetCursor(LoadCursorA(0, IDC_ARROW));
}
