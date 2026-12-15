#include "raw_indexed_bitmap_runtime.h"

#include <windows.h>

#pragma comment(lib, "kernel32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Each image owns two independently locked global blocks.
// An image created without a resource can have just the header.
Image::~Image()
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
