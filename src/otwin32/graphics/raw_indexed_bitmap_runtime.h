#ifndef OTWIN_GRAPHICS_RAW_INDEXED_BITMAP_RUNTIME_H
#define OTWIN_GRAPHICS_RAW_INDEXED_BITMAP_RUNTIME_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

struct tagBITMAPINFO;

#pragma pack(push, 1)
// ANIMATE.H. Image remembers the last draw position for sprite updates.
struct Image {
    void* hbits;
    unsigned char* bits;
    void* hbi;
    tagBITMAPINFO* bi;
    unsigned int height;
    unsigned int width;
    int x;
    int y;

    Image(void* hInstance, int w, int h, const void* ResID);

    ~Image();

    void DrawImage(void* screen_hDC, int x1, int y1);
};
#pragma pack(pop)

typedef char ImageSizeCheck[sizeof(Image) == 0x20 ? 1 : -1];

#endif
