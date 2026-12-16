// TRVBOX.CPP. ~TrottyOxClass (Win16 18:1678).
#include "trvbox.h"

TrottyOxClass::~TrottyOxClass()
{
    if (hSkyRgn != 0) {
        DeleteObject(hSkyRgn);
    }

    DeleteObject(hGroundRgn);
}
