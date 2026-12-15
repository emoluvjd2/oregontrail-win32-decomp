// TRVBOX.CPP. ~TrottyOxClass (Win16 18:1678).
#include "trvbox.h"

#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

TrottyOxClass::~TrottyOxClass()
{
    if (hSkyRgn != 0) {
        DeleteObject(hSkyRgn);
    }

    DeleteObject(hGroundRgn);
}

#pragma optimize("", on)
