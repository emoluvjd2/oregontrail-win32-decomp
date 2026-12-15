// ANIMATE.CPP. The indexed image owns a copy of the resource pixels.
#include <windows.h>
#include <string.h>
#include "raw_indexed_bitmap_runtime.h"

#pragma intrinsic(memcpy)

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "gdi32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Allocate the bitmap header even for an empty image. With a resource ID,
// copy the pixels so they stay available after the resource is released.
Image::Image(
    HINSTANCE hInstance,
    int w,
    int h,
    const void* ResID)
    : height(h),
      width(w),
      x(0),
      y(0)
{
    HRSRC info;
    HGLOBAL hCopy;
    HGLOBAL hResource;
    DWORD size;
    void* pixels;

    hbi = 0;
    hbits = 0;
    bi = 0;
    bits = 0;

    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(WORD));
    bi = (BITMAPINFO*)GlobalLock(hbi);

    if (ResID != 0) {
        info = FindResourceA(
            hInstance,
            (LPCSTR)ResID,
            RT_RCDATA);
        hbits = LoadResource(hInstance, info);
        bits = (unsigned char*)LockResource(hbits);
        size = SizeofResource(hInstance, info);
        hCopy = GlobalAlloc(GMEM_FIXED, size);
        pixels = GlobalLock(hCopy);
        memcpy(pixels, bits, size);
        hResource = hbits;
        bits = (unsigned char*)pixels;
        FreeResource(hResource);
        hbits = hCopy;
    }
}

struct BitmapOrigin {
    const int& x;
    const int& y;

    BitmapOrigin(const int& left, const int& top) : x(left), y(top) {}
};

static inline void DrawIndexedDib(
    Image& image,
    HDC dc,
    const BitmapOrigin& destination)
{
    int width;
    int height;
    int x;
    int y;

    // Save the coordinates passed to GDI, even when the call fails.
    height = image.height;
    width = image.width;
    y = destination.y;
    x = destination.x;
    StretchDIBits(
        dc, x, y, width, height,
        0, 0, width, height,
        image.bits, image.bi, DIB_PAL_COLORS, SRCCOPY);
    image.x = x;
    image.y = y;
}

// Build an 8-bit bitmap header at draw time. Each color table entry
// selects the same numbered slot in the active palette.
void Image::DrawImage(HDC screen_hDC, int x1, int y1)
{
    WORD* pal;
    int i;

    if (bits != 0 && bi != 0) {
        bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi->bmiHeader.biPlanes = 1;
        bi->bmiHeader.biBitCount = 8;
        bi->bmiHeader.biWidth = width;
        bi->bmiHeader.biHeight = height;
        bi->bmiHeader.biCompression = BI_RGB;
        bi->bmiHeader.biSizeImage = 0;
        bi->bmiHeader.biXPelsPerMeter = 0;
        bi->bmiHeader.biYPelsPerMeter = 0;
        bi->bmiHeader.biClrImportant = 0;
        bi->bmiHeader.biClrUsed = 0;

        pal = (WORD*)((BYTE*)bi + bi->bmiHeader.biSize);
        for (i = 0; i < 256; ++i)
            *pal++ = (WORD)i;

        const BitmapOrigin destination(x1, y1);
        DrawIndexedDib(*this, screen_hDC, destination);
    }
}

#pragma optimize("", on)
