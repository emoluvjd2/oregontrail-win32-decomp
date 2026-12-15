#define WIN32_LEAN_AND_MEAN
// TRVBOX.CPP. UpdateColors (Win16 18:1923).
#include "../app/main.h"
#include "trvbox.h"
#include "usergame.h"
#include "travel_settings.h"
#include "../constant.h"
#include "../app/video_mode.h"

#pragma comment(lib, "gdi32.lib")

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// Change the two reserved palette entries used by the ground and sky.
// A fade reads the previous sky color back, so each call advances one step.
void TrottyOxClass::UpdateColors(int timeOfDay)
{
    PALETTEENTRY* palEntry;
    union {
        PALETTEENTRY entry;
        COLORREF color;
    } sample;
    PALETTEENTRY& entry = sample.entry;

    if (ScreenMode::video_256 == 0) {
        return;
    }

    // A longer half-day means more ticks and smaller changes per call.
    int fadeInc = 64 / Main::simSpeed;

    // Snow on the ground takes priority over accumulated rain.
    if (CUserGame::usergame->GetAccumsnow() > 0) {
        sample.color = RGB(252, 252, 255);
    } else if (CUserGame::usergame->GetAccumrain() > 20) {
        sample.color = RGB(58, 250, 0);
    } else {
        sample.color = RGB(220, 170, 0);
    }

    palEntry = &entry;
    palEntry->peFlags = PC_RESERVED;
    AnimatePalette(Main::hPal, ScreenMode::kGroundPaletteIndex, 1, palEntry);

    if (timeOfDay == sunset && CUserGame::usergame->GetWagonCondition() == wagonOK) {
        GetPaletteEntries(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, &entry);
        palEntry = &entry;

        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            if (palEntry->peRed > fadeInc) {
                palEntry->peRed -= fadeInc;
            } else {
                palEntry->peRed = 0;
            }

            if (palEntry->peGreen > fadeInc) {
                palEntry->peGreen -= fadeInc;
            } else {
                palEntry->peGreen = 0;
            }

            // Keep a blue sky until both other channels have faded.
            if (palEntry->peRed < fadeInc && palEntry->peGreen < fadeInc) {
                if (palEntry->peBlue > fadeInc) {
                    palEntry->peBlue -= fadeInc;
                } else {
                    palEntry->peBlue = 0;
                }
            }
        } else {
            if (palEntry->peRed > (fadeInc / 2)) {
                palEntry->peRed -= fadeInc / 2;
            } else {
                palEntry->peRed = 0;
            }

            if (palEntry->peGreen > (fadeInc / 2)) {
                palEntry->peGreen -= fadeInc / 2;
            } else {
                palEntry->peGreen = 0;
            }

            if (palEntry->peBlue > (fadeInc / 2)) {
                palEntry->peBlue -= fadeInc / 2;
            } else {
                palEntry->peBlue = 0;
            }
        }
    } else if (timeOfDay == night && CUserGame::usergame->GetWagonCondition() == wagonOK) {
        GetPaletteEntries(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, &entry);
        palEntry = &entry;

        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            // Restore blue fully before bringing back red and green.
            if (palEntry->peBlue != 250) {
                if (palEntry->peBlue < 250 - fadeInc * 2) {
                    palEntry->peBlue += fadeInc * 2;
                } else {
                    palEntry->peBlue = 250;
                }
            } else {
                if (palEntry->peRed < 99 - fadeInc * 2) {
                    palEntry->peRed += fadeInc * 2;
                } else {
                    palEntry->peRed = 99;
                }

                if (palEntry->peGreen < 215 - fadeInc * 2) {
                    palEntry->peGreen += fadeInc * 2;
                } else {
                    palEntry->peGreen = 215;
                }
            }
        } else {
            // Gray can overshoot for one frame. The test precedes
            // the addition, so a step of 16 takes 192 to 208, then 200.
            if (palEntry->peRed < 200) {
                palEntry->peRed += fadeInc;
            } else {
                palEntry->peRed = 200;
            }

            if (palEntry->peGreen < 200) {
                palEntry->peGreen += fadeInc;
            } else {
                palEntry->peGreen = 200;
            }

            if (palEntry->peBlue < 200) {
                palEntry->peBlue += fadeInc;
            } else {
                palEntry->peBlue = 200;
            }
        }
    } else {
        if (CUserGame::usergame->GetWeather() <= partlycloudy) {
            sample.color = RGB(99, 215, 250);
        } else {
            sample.color = RGB(200, 200, 200);
        }
        palEntry = &entry;
    }

    palEntry->peFlags = PC_RESERVED;
    AnimatePalette(Main::hPal, ScreenMode::kSkyPaletteIndex, 1, palEntry);
}

#pragma optimize("", on)
#pragma code_seg()
