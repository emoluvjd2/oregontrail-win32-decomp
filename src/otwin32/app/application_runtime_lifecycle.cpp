#include "main.h"
// Main window palette brushes, resource names and destruction.

#include "application_runtime_lifecycle.h"
#include <stddef.h>
#include <windows.h>
#include "video_mode.h"

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

void CleanupGameData();

#pragma optimize("s", off)
#pragma optimize("t", on)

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

#pragma optimize("", on)

#pragma optimize("s", off)
#pragma optimize("t", on)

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

#pragma code_seg()
#pragma optimize("", on)

typedef char ApplicationPositionedBitmapSizeCheck_004044f0[
    sizeof(DIBObj) == 0x28 ? 1 : -1];
typedef char MainWindowRuntimeObjectSizeCheck_00405a40[
    sizeof(MainWindow) == 0xc0 ? 1 : -1];
typedef char MainWindowRuntimeMainWindowOffsetCheck_00405a40[
    offsetof(MainWindow, hWnd) == 0x04 ? 1 : -1];
typedef char MainWindowRuntimeFlowStateOffsetCheck_00405a40[
    offsetof(MainWindow, appState) == 0x08 ? 1 : -1];
typedef char MainWindowRuntimeDialogProcOffsetCheck_00405a40[
    offsetof(MainWindow, nonModalDlgProcInst) == 0x0c ? 1 : -1];
typedef char MainWindowRuntimeInteractionOffsetCheck_00405a40[
    offsetof(MainWindow, hEditBox) == 0x10 ? 1 : -1];
typedef char MainWindowBorderLayoutCheck[
    offsetof(MainWindow, frame1) == 0x14 &&
    offsetof(MainWindow, frame2) == 0x3c &&
    offsetof(MainWindow, frame3) == 0x64 &&
    offsetof(MainWindow, frame4) == 0x8c ? 1 : -1];
typedef char MainWindowRuntimeOverlayOffsetCheck_00405a40[
    offsetof(MainWindow, splash) == 0xb4 ? 1 : -1];
typedef char MainWindowRuntimeTimerOffsetCheck_00405a40[
    offsetof(MainWindow, hTimer) == 0xb8 ? 1 : -1];
typedef char MainWindowRuntimeTimerFlagOffsetCheck_00405a40[
    offsetof(MainWindow, showSplash) == 0xbc ? 1 : -1];
