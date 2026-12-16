#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/main.h"
#include "../app/application_runtime_lifecycle.h"
#include "../app/video_mode.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

// Copy the resource's RGB entries into the window palette. In 256-color
// mode, reserve the cycling colors and the sky and ground entries so
// Windows keeps those slots distinct even when their colors coincide.
int MainWindow::InitPalette()
{
    HRSRC resource_info;
    HGLOBAL resource_data;
    unsigned char* resource_bytes;
    HGLOBAL palette_handle;
    LOGPALETTE* palette;
    unsigned char* palette_entry;
    HDC dc;
    int index;
    unsigned char* source;
    int count;
    unsigned char red;

    resource_info = FindResourceA(
        Main::hInstance,
        MAKEINTRESOURCE(0x258),
        MAKEINTRESOURCE(0x7d8));
    if (resource_info == 0) {
        return 0;
    }

    resource_data = LoadResource(Main::hInstance, resource_info);
    if (resource_data == 0) {
        return 0;
    }

    resource_bytes = (unsigned char*)LockResource(resource_data);
    palette_handle = GlobalAlloc(
        GMEM_MOVEABLE, sizeof(LOGPALETTE) + ScreenMode::kColorCount * sizeof(PALETTEENTRY));
    if (palette_handle == 0) {
        FreeResource(resource_data);
        return 0;
    }

    palette = (LOGPALETTE*)GlobalLock(palette_handle);
    palette->palVersion = ScreenMode::kPaletteVersion;
    index = 0;
    // The entry count occupies two bytes at offset 22. Four-byte color
    // records follow immediately at offset 24.
    palette->palNumEntries = *(unsigned short*)(resource_bytes + 0x16);

    if (*(unsigned short*)(resource_bytes + 0x16) > 0) {
        palette_entry = (unsigned char*)palette->palPalEntry;
        source = resource_bytes + 0x18;
        do {
            // Both cursors advance one record before the stores. Copy the
            // three color components and start each entry with clear flags.
            red = source[0];
            palette_entry += 4;
            source += 4;
            ++index;
            palette_entry[-4] = red;
            palette_entry[-3] = source[-3];
            palette_entry[-2] = source[-2];
            palette_entry[-1] = 0;
        } while (index < (int)*(unsigned short*)(resource_bytes + 0x16));
    }

    FreeResource(resource_data);

    if (ScreenMode::video_256 != 0) {
        // Palette cycling needs a distinct hardware entry for each step,
        // even when two of the initial colors happen to be identical.
        for (count = 0; count < ScreenMode::kWaterColorCount; ++count)
            palette->palPalEntry[ScreenMode::kWaterCycleStart + count].peFlags =
                PC_RESERVED | PC_NOCOLLAPSE;

        for (count = 0; count < ScreenMode::kSecondColorCount; ++count)
            palette->palPalEntry[ScreenMode::kSecondCycleStart + count].peFlags =
                PC_RESERVED | PC_NOCOLLAPSE;

        palette->palPalEntry[ScreenMode::kSkyPaletteIndex].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
        palette->palPalEntry[ScreenMode::kGroundPaletteIndex].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
    }

    Main::hPal = CreatePalette(palette);
    UnrealizeObject(Main::hPal);

    dc = GetDC(hWnd);
    SelectPalette(dc, Main::hPal, 0);
    RealizePalette(dc);
    ReleaseDC(hWnd, dc);

    GlobalUnlock(palette_handle);
    GlobalFree(palette_handle);
    return 1;
}
