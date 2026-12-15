#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")

#include "rafting.h"

enum {
    kCliffWidth = 72,
    kCliffHeight = 76,
    kRightBank = 412,
    kLeftBank = 52,
    kTop = 19
};

#pragma optimize("s", off)
#pragma optimize("t", on)

// RAFTING.CPP. Both banks advance together through eight frames.
// Each column holds two 72-by-76 strips, one for each bank.
void Rafting::MoveCliffs(HDC raftDC)
{
    DWORD tick = timeGetTime();
    DWORD elapsed = tick - cliff_tic;

    if (elapsed > 300) {
        cliff_tic = tick;
        StretchDIBits(
            raftDC,
            kLeftBank,
            kTop,
            kCliffWidth,
            kCliffHeight,
            cliff_frame * kCliffWidth,
            kCliffHeight,
            kCliffWidth,
            kCliffHeight,
            cliffs,
            cliffbi,
            DIB_PAL_COLORS,
            SRCCOPY);

        StretchDIBits(
            raftDC,
            kRightBank,
            kTop,
            kCliffWidth,
            kCliffHeight,
            cliff_frame * kCliffWidth,
            0,
            kCliffWidth,
            kCliffHeight,
            cliffs,
            cliffbi,
            DIB_PAL_COLORS,
            SRCCOPY);

        ++cliff_frame;
        if (cliff_frame > 7) {
            cliff_frame = 0;
        }
    }
}

#pragma optimize("", on)
