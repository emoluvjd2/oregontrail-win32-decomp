// OTCTRL.CPP. DIBObj owns both global memory blocks.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "positioned_bitmap_descriptor_state.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

DIBObj::DIBObj()
{
    hbi = 0;
    hbits = 0;
    dibBits = 0;
    bi = 0;
}

DIBObj::DIBObj(HINSTANCE hInstance, int resID)
{
    hbi = 0;
    hbits = 0;
    dibBits = 0;
    bi = 0;
    LoadRes(hInstance, resID);
}

// Release each allocated block separately so cleanup also works when
// the loader created the header but could not load the pixels.
DIBObj::~DIBObj()
{
    if (hbi != 0) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
    }
    if (hbits != 0) {
        GlobalUnlock(hbits);
        GlobalFree(hbits);
    }
}

#pragma optimize("", on)
