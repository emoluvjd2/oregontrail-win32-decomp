// OTCTRL.CPP. The palette maps each of the 256 indices to the system palette.
#include <windows.h>
#include <string.h>
#include "positioned_bitmap_descriptor_state.h"

#pragma pack(push, 1)
struct DIBRes {
    short x;
    short y;
    short width;
    short height;
    short bitmapRes; // Win95 tests the ID as a signed word.
};

#pragma pack(pop)

static inline BITMAPINFOHEADER* LockDIBHeader(HGLOBAL block)
{
    return static_cast<BITMAPINFOHEADER*>(GlobalLock(block));
}

// Build an 8-bit bitmap header and copy the raw pixels into owned storage.
// A zero width or height keeps the entire previous destination rectangle.
int DIBObj::LoadDIB(
    void* hInstance,
    unsigned short resID,
    short ix,
    short iy,
    short iwidth,
    short iheight)
{
    if (iwidth != 0 && iheight != 0) {
        x = ix;
        rect.left = ix;

        y = iy;
        rect.top = iy;

        width = iwidth;
        height = iheight;
        rect.right = ix + iwidth;
        rect.bottom = iy + iheight;
    }

    if (hbi != 0) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
        hbi = 0;
    }

    if (hbits != 0) {
        FreeResource(hbits);
        hbits = 0;
    }

    // The raw resource has no bitmap header. Reserve one word per
    // color for the index into the palette selected at draw time.
    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(WORD));
    if (hbi == 0) {
        return 0;
    }

    bi = LockDIBHeader(hbi);
    bi->biSize = sizeof(BITMAPINFOHEADER);
    bi->biPlanes = 1;
    bi->biBitCount = 8;
    bi->biWidth = width;
    bi->biHeight = height;
    bi->biCompression = 0;
    bi->biSizeImage = 0;
    bi->biXPelsPerMeter = 0;
    bi->biYPelsPerMeter = 0;
    bi->biClrImportant = 0;
    bi->biClrUsed = 0;

    // Map pixel value i straight to palette slot i, so a palette
    // change recolors the image without changing the pixel buffer.
    WORD* pal = (WORD*)((BYTE*)bi + bi->biSize);
    for (short i = 0; i < 256; ++i)
        *pal++ = i;

    if (resID == 0) {
        return 0;
    }

    HRSRC resource_info = FindResourceA(
        hInstance,
        MAKEINTRESOURCE(resID),
        RT_RCDATA);
    hbits = LoadResource(hInstance, resource_info);
    if (hbits != 0) {
        dibBits =
            static_cast<unsigned char*>(LockResource(hbits));
        if (dibBits != 0) {
            // Take a private copy before releasing the resource. From here on
            // hbits refers to the copy and dibBits points to its pixels.
            DWORD resource_bytes = SizeofResource(hInstance, resource_info);
            HGLOBAL owned_pixels_handle = GlobalAlloc(GMEM_FIXED, resource_bytes);
            void* owned_pixels = GlobalLock(owned_pixels_handle);
            memcpy(owned_pixels, dibBits, resource_bytes);
            dibBits = static_cast<unsigned char*>(owned_pixels);
            FreeResource(hbits);
            hbits = owned_pixels_handle;
            return 1;
        }

        return 0;
    }

    return 0;
}

// Treat the signed resource ID as a 16-bit unsigned value and forward
// the rectangle unchanged to the bitmap loader.
int DIBObj::LoadDIB(
    void* hInstance,
    short resID,
    short ix,
    short iy,
    short iwidth,
    short iheight)
{
    return LoadDIB(
        hInstance,
        static_cast<unsigned short>(resID),
        ix,
        iy,
        iwidth,
        iheight);
}

#include "dibres.inl"
