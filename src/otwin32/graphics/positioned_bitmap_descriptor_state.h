#ifndef OTWIN_GRAPHICS_POSITIONED_BITMAP_DESCRIPTOR_STATE_H
#define OTWIN_GRAPHICS_POSITIONED_BITMAP_DESCRIPTOR_STATE_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered Product state requires 32-bit Microsoft C++."
#endif

#pragma pack(push, 1)
struct tagBITMAPINFOHEADER;

// OTCTRL.CPP. The Win32 resource retains signed 16-bit coordinates and
// a separate rectangle with 32-bit edges.
struct DIBRect {
    long left, top, right, bottom;
};

struct DIBObj {
    void* hbi;
    void* hbits;
    tagBITMAPINFOHEADER* bi;
    unsigned char* dibBits;
    short x;
    short y;
    short width;
    short height;
    DIBRect rect;

    DIBObj();
    DIBObj(void* hInstance, int resID);
    ~DIBObj();

    int Display(void* hDC, int xOffset = 0, int yOffset = 0);

    int LoadDIB(
        void* hInstance,
        short resID,
        short ix,
        short iy,
        short iwidth,
        short iheight);
    int LoadDIB(
        void* hInstance,
        unsigned short resID,
        short ix,
        short iy,
        short iwidth,
        short iheight);
    int LoadRes(
        void* hInstance,
        short resID);
};

// OTCTRL.CPP. Panel and bitmap resources use signed 16-bit coordinates.
enum { RT_DIBOBJ = 2002, RT_RAISEDPANEL = 2010 };

struct RaisedPanelRes {
    short x, y, width, height;
};
#pragma pack(pop)

typedef char RaisedPanelResSizeCheck[sizeof(RaisedPanelRes) == 8 ? 1 : -1];
typedef char DIBObjSizeCheck[
    sizeof(DIBObj) == 0x28 ? 1 : -1];

#endif
