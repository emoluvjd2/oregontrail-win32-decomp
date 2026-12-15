#ifndef OTWIN_VIDEO_MODE_H
#define OTWIN_VIDEO_MODE_H

// OREGON.CPP. MainWindow::CheckVideoMode selects indexed palette colors.
struct ScreenMode {
    enum {
        kSkyPaletteIndex = 0xe2,
        kGroundPaletteIndex = 0xe3,
        kWaterCycleStart = 113,
        kWaterColorCount = 8,
        kSecondCycleStart = 186,
        kSecondColorCount = 6,
        kColorCount = 256,
        kBitsPerPixel = 8,
        kPaletteVersion = 0x300
    };

    static int video_256;
};

#endif
