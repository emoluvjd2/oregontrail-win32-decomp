// OREGON.CPP. Set up the palette, frame and splash image.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "main.h"
#include "application_runtime_lifecycle.h"
#include "video_mode.h"
#include "oregon.h"

enum { kGamePalette = 600, kPaletteResourceType = 2008 };

// Copy the resource's RGB entries into the window palette. In 256-color
// mode, reserve the cycling colors and the sky and ground entries so
// Windows keeps those slots distinct even when their colors coincide.
int MainWindow::InitPalette()
{
    // A 20-byte file header precedes the Windows palette. Its version
    // and entry count are 16-bit words on both Windows targets.
    struct PalRes {
        char header[20];
        WORD version, numEntries;
        PALETTEENTRY palEntry[ScreenMode::kColorCount];
    };

    PalRes* palRes;
    int i;
    HDC hDC;
    HRSRC hResource;
    HGLOBAL hGlobal;
    HGLOBAL hLogPal;
    LOGPALETTE* logPal;

    hResource = FindResourceA(
        Main::hInstance,
        MAKEINTRESOURCE(kGamePalette),
        MAKEINTRESOURCE(kPaletteResourceType));
    if (hResource == 0) {
        return 0;
    }

    hGlobal = LoadResource(Main::hInstance, hResource);
    if (hGlobal == 0) {
        return 0;
    }

    palRes = (PalRes*)LockResource(hGlobal);
    hLogPal = GlobalAlloc(
        GMEM_MOVEABLE, sizeof(LOGPALETTE) + ScreenMode::kColorCount * sizeof(PALETTEENTRY));
    if (hLogPal == 0) {
        FreeResource(hGlobal);
        return 0;
    }

    logPal = (LOGPALETTE*)GlobalLock(hLogPal);
    logPal->palVersion = ScreenMode::kPaletteVersion;
    logPal->palNumEntries = palRes->numEntries;

    // Copy the color components. Only the cycling and background entries
    // below need flags in the new palette.
    for (i = 0; i < palRes->numEntries; ++i) {
        logPal->palPalEntry[i].peRed = palRes->palEntry[i].peRed;
        logPal->palPalEntry[i].peGreen = palRes->palEntry[i].peGreen;
        logPal->palPalEntry[i].peBlue = palRes->palEntry[i].peBlue;
        logPal->palPalEntry[i].peFlags = 0;
    }

    FreeResource(hGlobal);

    if (ScreenMode::video_256 != 0) {
        // Palette cycling needs a distinct hardware entry for each step,
        // even when two of the initial colors happen to be identical.
        for (i = 0; i < ScreenMode::kWaterColorCount; ++i)
            logPal->palPalEntry[ScreenMode::kWaterCycleStart + i].peFlags =
                PC_RESERVED | PC_NOCOLLAPSE;

        for (i = 0; i < ScreenMode::kSecondColorCount; ++i)
            logPal->palPalEntry[ScreenMode::kSecondCycleStart + i].peFlags =
                PC_RESERVED | PC_NOCOLLAPSE;

        logPal->palPalEntry[ScreenMode::kSkyPaletteIndex].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
        logPal->palPalEntry[ScreenMode::kGroundPaletteIndex].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
    }

    Main::hPal = CreatePalette(logPal);
    UnrealizeObject(Main::hPal);

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    ReleaseDC(hWnd, hDC);

    GlobalUnlock(hLogPal);
    GlobalFree(hLogPal);
    return 1;
}

// Load the four borders in the order they are drawn by Paint.
void MainWindow::LoadFrame()
{
    RECT client_rect;

    GetClientRect(hWnd, &client_rect);

    frame1.LoadRes(Main::hInstance, FRAME1);
    frame2.LoadRes(Main::hInstance, FRAME2);
    frame3.LoadRes(Main::hInstance, FRAME3);
    frame4.LoadRes(Main::hInstance, FRAME4);

    // Anchor the lower border to the client area on a short display.
    if (client_rect.bottom < frame4.rect.bottom) {
        int top = client_rect.bottom - frame4.height;
        frame4.y = (short)top;
        frame4.rect.top = top;
        frame4.rect.bottom = client_rect.bottom;
    }
}

void MainWindow::LoadSplash()
{
    RECT client_rect;

    GetClientRect(hWnd, &client_rect);

    DIBObj* bitmap = new DIBObj(Main::hInstance, SPLASH);

    int client_bottom = client_rect.bottom;
    splash = bitmap;

    // The opening image sits inside the four ten-pixel borders.
    if (client_bottom - client_rect.top - 20 < bitmap->height) {
        bitmap->height =
            (short)client_rect.bottom - (short)client_rect.top - 20;
        bitmap = splash;
        bitmap->rect.bottom = bitmap->height + bitmap->rect.top;
    }

    if (client_rect.right - client_rect.left - 20 < splash->width) {
        splash->width =
            (short)client_rect.right - (short)client_rect.left - 20;
        splash->rect.right =
            splash->width + splash->rect.left;
    }
}
