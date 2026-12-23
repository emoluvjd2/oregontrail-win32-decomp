// OTCTRL.CPP. Raised borders and palette bitmaps use rectangles from dialog resources.
#include "otctrl.h"
#include <string.h>

struct DIBRes {
    short x;
    short y;
    short width;
    short height;
    short bitmapRes; // Win95 tests the ID as a signed word.
};

// Draw a two-pixel border between highlights and shadows. The light
// edges run along the outer top and left and the inner bottom and right.
void RaisedPanel::Display(HDC hDC)
{
    HPEN hEdgePen;
    HPEN hShadowPen;
    HPEN hLightPen;
    HPEN hOldPen;

    if (hDC != 0) {
        hEdgePen = CreatePen(PS_SOLID, kPanelBorder, PALETTEINDEX(87));
        hOldPen = SelectObject(hDC, hEdgePen);

        MoveToEx(hDC, rect.left + 1, rect.top + 1, 0);
        LineTo(hDC, rect.right - 1, rect.top + 1);
        LineTo(hDC, rect.right - 1, rect.bottom - 1);
        LineTo(hDC, rect.left + 1, rect.bottom - 1);
        LineTo(hDC, rect.left + 1, rect.top + 1);

        hShadowPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(136));
        SelectObject(hDC, hShadowPen);

        MoveToEx(hDC, rect.left + kPanelBorder, rect.top + kPanelBorder, 0);
        LineTo(hDC, rect.right - kPanelBorder, rect.top + kPanelBorder);
        MoveToEx(hDC, rect.right, rect.top, 0);
        LineTo(hDC, rect.right, rect.bottom);
        LineTo(hDC, rect.left, rect.bottom);
        MoveToEx(hDC, rect.left + kPanelBorder, rect.top + kPanelBorder, 0);
        LineTo(hDC, rect.left + kPanelBorder, rect.bottom - kPanelBorder);

        hLightPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(131));
        SelectObject(hDC, hLightPen);

        MoveToEx(hDC, rect.left, rect.top, 0);
        LineTo(hDC, rect.right, rect.top);
        MoveToEx(hDC, rect.right - kPanelBorder, rect.top + kPanelBorder, 0);
        LineTo(hDC, rect.right - kPanelBorder, rect.bottom - kPanelBorder);
        MoveToEx(hDC, rect.left + kPanelBorder, rect.bottom - kPanelBorder, 0);
        LineTo(hDC, rect.right - kPanelBorder, rect.bottom - kPanelBorder);
        MoveToEx(hDC, rect.left, rect.top, 0);
        LineTo(hDC, rect.left, rect.bottom);

        SelectObject(hDC, hOldPen);
        DeleteObject(hEdgePen);
        DeleteObject(hShadowPen);
        DeleteObject(hLightPen);
    }
}

// Convert the panel resource's origin and dimensions into the four
// edges used to draw its border.
int RaisedPanel::LoadRes(HINSTANCE hInstance, LPCSTR resID)
{
    HGLOBAL hGlobal;
    const RaisedPanelRes* panRes;

    if (resID == 0) {
        return 0;
    }

    hGlobal = LoadResource(
        hInstance,
        FindResourceA(hInstance, resID, MAKEINTRESOURCE(RT_RAISEDPANEL)));
    if (hGlobal == 0) {
        return 0;
    }

    panRes = static_cast<const RaisedPanelRes*>(LockResource(hGlobal));
    rect.left = panRes->x;
    rect.top = panRes->y;
    rect.right = panRes->width + panRes->x;
    rect.bottom = panRes->height + panRes->y;
    FreeResource(hGlobal);
    return 1;
}

// Dialogs can allocate their panels before loading the layout resource.
RaisedPanel::RaisedPanel()
{
    memset(&rect, 0, sizeof rect);
}

// Start with empty handles so either constructor can use the same loader.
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

// beginSegWidth is the span from xOffset to the source's right edge.
// If the view extends past it, draw the balance from column zero.
int DIBObj::Display(void* hDC, int xOffset, int yOffset)
{
    void* bits;
    BITMAPINFOHEADER* info;
    int endSegWidth;
    int beginSegWidth;

    bits = dibBits;
    if (bits == 0) {
        return 0;
    }

    info = bi;
    // The destination width stays fixed while the source scrolls.
    // A single copy suffices until the right edge comes into view.
    endSegWidth = width;
    beginSegWidth = info->biWidth - xOffset;
    if (beginSegWidth < endSegWidth) {
        endSegWidth = endSegWidth - beginSegWidth;
        StretchDIBits(
            hDC,
            x,
            y,
            beginSegWidth,
            height,
            xOffset,
            yOffset,
            beginSegWidth,
            height,
            bits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
        // Continue at source column zero on the same scan lines. Place this
        // strip immediately to the right of the first one.
        StretchDIBits(
            hDC,
            x + beginSegWidth,
            y,
            endSegWidth,
            height,
            0,
            yOffset,
            endSegWidth,
            height,
            dibBits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
    } else {
        StretchDIBits(
            hDC,
            x,
            y,
            endSegWidth,
            height,
            xOffset,
            yOffset,
            endSegWidth,
            height,
            bits,
            (LPBITMAPINFO)bi,
            DIB_PAL_COLORS,
            SRCCOPY);
    }

    return 1;
}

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
    hbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + kDIBColors * sizeof(WORD));
    if (hbi == 0) {
        return 0;
    }

    bi = LockDIBHeader(hbi);
    bi->biSize = sizeof(BITMAPINFOHEADER);
    bi->biPlanes = kDIBPlanes;
    bi->biBitCount = kDIBDepth;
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
    for (short i = 0; i < kDIBColors; ++i)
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

// A descriptor can supply a rectangle without a bitmap. The store
// fills that rectangle later with the image for the current stop.
int DIBObj::LoadRes(void* hInstance, short resID)
{
    HGLOBAL hGlobal;
    DIBRes *dibRes;

    // The Win95 program sign-extends resID. Win16 uses an unsigned ID.
    if (!resID)
        return 0;
    if ((hGlobal = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)(long)resID, MAKEINTRESOURCE(RT_DIBOBJ)))) == 0)
        return 0;
    if ((dibRes = (DIBRes *)LockResource(hGlobal)) == 0)
        return 0;

    rect.left = x = dibRes->x;
    rect.top = y = dibRes->y;
    width = dibRes->width;
    height = dibRes->height;
    rect.right = dibRes->x + dibRes->width;
    rect.bottom = dibRes->y + dibRes->height;
    if (dibRes->bitmapRes > 0)
        LoadDIB(hInstance, (unsigned short)dibRes->bitmapRes, x, y, width, height);

    FreeResource(hGlobal);
    return 1;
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
