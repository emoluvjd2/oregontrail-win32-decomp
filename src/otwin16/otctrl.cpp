// Draw palette bitmaps, panels and buttons in game windows.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constants.h"
#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
// OTCTRL.CPP. Raised panels and palette bitmaps for the travel window
// and the store, welcome and event dialogs.
//
// The two controls use the same rectangle convention. A resource gives
// the upper left corner and a size in pixels. The drawing code needs
// the coordinates of the opposite corner as well. A DIB also retains
// its width and height for copying pixels from a larger image.
//
// A panel is a narrow raised rim. The caller paints its interior.
// Draw the background stroke first, then add two one-pixel outlines.
// Light comes from the upper left, so the colors on the inner edge
// reverse those on the outer edge.
//
//                         Top and left          Bottom and right
//     Outside edge        clr_lighted           clr_shadow
//     Inside edge         clr_shadow            clr_lighted
//

// Restore the caller's pen before deleting any of the three pens.
void RaisedPanel::Display(HDC hDC)
{
    int retval;
    HPEN hOldPen, hEdgePen, hShadowPen, hLightPen;

    if (!hDC)
        return;

    hEdgePen = CreatePen(PS_SOLID, 2, PALETTEINDEX(clr_background));
    hOldPen = SelectObject(hDC, hEdgePen);
    MoveTo(hDC, rect.left + 1, rect.top + 1);
    LineTo(hDC, rect.right - 1, rect.top + 1);
    LineTo(hDC, rect.right - 1, rect.bottom - 1);
    LineTo(hDC, rect.left + 1, rect.bottom - 1);
    LineTo(hDC, rect.left + 1, rect.top + 1);

    hShadowPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(clr_shadow));
    SelectObject(hDC, hShadowPen);
    MoveTo(hDC, rect.left + 2, rect.top + 2);
    LineTo(hDC, rect.right - 2, rect.top + 2);
    MoveTo(hDC, rect.right, rect.top);
    LineTo(hDC, rect.right, rect.bottom);
    LineTo(hDC, rect.left, rect.bottom);
    MoveTo(hDC, rect.left + 2, rect.top + 2);
    LineTo(hDC, rect.left + 2, rect.bottom - 2);

    hLightPen = CreatePen(PS_SOLID, 1, PALETTEINDEX(clr_lighted));
    SelectObject(hDC, hLightPen);
    MoveTo(hDC, rect.left, rect.top);
    LineTo(hDC, rect.right, rect.top);
    MoveTo(hDC, rect.right - 2, rect.top + 2);
    LineTo(hDC, rect.right - 2, rect.bottom - 2);
    MoveTo(hDC, rect.left + 2, rect.bottom - 2);
    LineTo(hDC, rect.right - 2, rect.bottom - 2);
    MoveTo(hDC, rect.left, rect.top);
    LineTo(hDC, rect.left, rect.bottom);

    SelectObject(hDC, hOldPen);
    retval = DeleteObject(hEdgePen);
    retval = DeleteObject(hShadowPen);
    retval = DeleteObject(hLightPen);
}

// Load a panel's position and size. Failure leaves the old rectangle
// intact. The resource ID and type are both unsigned words.
// Win16 accepts a numeric identifier in place of a string pointer.
int RaisedPanel::LoadRes(unsigned int hInstance, unsigned int resID)
{
    HGLOBAL hGlobal;
    RaisedPanelRes *panRes;

    if (!resID)
        return 0;

    // The panel descriptor is a separate resource from any bitmap.
    if ((hGlobal = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)resID,
                         MAKEINTRESOURCE(RT_RAISEDPANEL)))) == 0)
        return 0;

    panRes = (RaisedPanelRes *)LockResource(hGlobal);

    rect.left = panRes->x;
    rect.top = panRes->y;
    rect.right = panRes->x + panRes->width;
    rect.bottom = panRes->y + panRes->height;

    UnlockResource(hGlobal);
    FreeResource(hGlobal);

    return 1;
}


// A panel can start empty and receive its rectangle later. Dialogs use
// this form when their controls are members of a larger structure.
// The dialog loads each control after allocating that structure.

RaisedPanel::RaisedPanel()
{
    memset(&rect, 0, sizeof rect);
}

// A missing resource gives the same empty panel as the default constructor.

RaisedPanel::RaisedPanel(unsigned int hInstance, unsigned int resID)
{
    if (!LoadRes(hInstance, resID))
        memset(&rect, 0, sizeof rect);
}

// Panels positioned by the caller take the same four measurements as
// the descriptor. Adding the full width and height puts the far edges
// at the coordinates used by the outer highlight and shadow.

RaisedPanel::RaisedPanel(int x, int y, int width, int height)
{
    rect.left = x;
    rect.top = y;
    rect.right = x + width;
    rect.bottom = y + height;
}

// DIBObj draws an eight-bit bitmap in the current palette. A descriptor
// supplies a destination rectangle and, optionally, a bitmap resource.
// An object with just a rectangle can receive its pixels later.
//
// Both constructors start with no allocated header and no locked pixels.

DIBObj::DIBObj()
{
    hbi = 0;
    hbits = 0;
    dibBits = 0;
    bi = 0;
}

DIBObj::DIBObj(unsigned int hInstance, unsigned int resID)
{
    hbi = 0;
    hbits = 0;
    dibBits = 0;
    bi = 0;
    LoadRes(hInstance, resID);
}

// Release the two handles independently. A descriptor can omit the bitmap.
// The object owns the bitmap header and its palette table.
// The resource manager owns the pixels, so release them with FreeResource.
DIBObj::~DIBObj()
{
    int retval;

    if (hbi) {
        retval = GlobalUnlock(hbi);
        retval = GlobalFree(hbi);
    }
    if (hbits) {
        retval = GlobalUnlock(hbits);
        retval = FreeResource(hbits);
    }
}

// Display a window onto the bitmap. The offsets select the first source
// pixel. The destination always begins at the object's drawing origin.
//
// A successful return means the object had pixels to draw. The caller
// does not receive the number of scan lines reported by StretchDIBits.
int DIBObj::Display(HDC hDC, int xOffset, int yOffset)
{
    int retval;

    if (!dibBits)
        return 0;

    // A scrolling background can cross the right edge of the bitmap.
    // Draw the part up to that edge, then continue from column zero.
    if (bi->biWidth - xOffset < width) {
        // The first strip ends at the right edge of the source. Its
        // width is also the horizontal offset of the second strip
        // from the left edge of the destination.
        int endSegWidth = bi->biWidth - xOffset;
        int beginSegWidth = width - endSegWidth;
        int wrapLoc = endSegWidth;
        retval = StretchDIBits(hDC, x, y, endSegWidth, height,
                               xOffset, yOffset, endSegWidth, height,
                               dibBits, (LPBITMAPINFO)bi,
                               DIB_PAL_COLORS, SRCCOPY);
        retval = StretchDIBits(hDC, x + wrapLoc, y, beginSegWidth, height,
                               0, yOffset, beginSegWidth, height,
                               dibBits, (LPBITMAPINFO)bi,
                               DIB_PAL_COLORS, SRCCOPY);
    } else {
        retval = StretchDIBits(hDC, x, y, width, height,
                               xOffset, yOffset, width, height,
                               dibBits, (LPBITMAPINFO)bi,
                               DIB_PAL_COLORS, SRCCOPY);
    }
    return 1;
}

// Replace the pixels without loading a new descriptor. This lets a
// dialog keep its layout and select a different bitmap at each stop.
// The bitmap header describes the pixels in the new resource. It uses
// one byte per pixel and a table of 256 palette entries.

int DIBObj::LoadDIB(unsigned int hInstance, unsigned int resID,
                    int ix, int iy, int iwidth, int iheight)
{
    int retval;
    int i;
    WORD *pal;


    // A zero dimension keeps the whole rectangle, including its origin.
    // The store uses this to substitute the current landmark image after
    // loading the common background descriptor.
    if (iwidth && iheight) {
        rect.left = x = ix;
        rect.top = y = iy;
        width = iwidth;
        height = iheight;
        rect.right = ix + iwidth;
        rect.bottom = iy + iheight;
    }

    // Release both parts of the old image before allocating its replacement.
    if (hbi) {
        GlobalUnlock(hbi);
        GlobalFree(hbi);
        hbi = 0;
    }
    if (hbits) {
        GlobalUnlock(hbits);
        retval = FreeResource(hbits);
        hbits = 0;
    }

    // The palette index table follows the header in the same allocation.
    hbi = GlobalAlloc(GMEM_FIXED,
                      sizeof(BITMAPINFOHEADER) +
                      256 * sizeof(WORD));
    if (!hbi) {
    loadFailed: return 0;  // Leave the caller free to try another bitmap.
    }
    bi = (LPBITMAPINFOHEADER)GlobalLock(hbi);
    bi->biSize = sizeof(BITMAPINFOHEADER);
    bi->biPlanes = 1;
    bi->biBitCount = 8;
    bi->biWidth = width;
    bi->biHeight = height;
    bi->biCompression = BI_RGB;
    bi->biSizeImage = 0;
    bi->biXPelsPerMeter = 0;
    bi->biYPelsPerMeter = 0;
    bi->biClrImportant = 0;
    bi->biClrUsed = 0;

    // DIB_PAL_COLORS maps each byte directly to a logical palette entry.
    pal = (WORD *)((BYTE *)bi + bi->biSize);
    for (i = 0; i < 256; ++i) {
        *pal = i;
        ++pal;
    }

    // Keep the pixels locked until replacement or destruction.
    if (!resID)
        goto loadFailed;

    if ((hbits = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)resID,
                         RT_RCDATA))) != 0) {
        if ((dibBits = (unsigned char huge *)LockResource(hbits)) != 0)
            return 1;
        else
            goto loadFailed;
    } else goto loadFailed;

}

// A DIB descriptor extends the four placement words of a panel with
// the resource ID of the pixels. The ID may be zero.
// LoadRes can still succeed in that case and leave the pixels for later.
// DIBRes occupies 10 bytes in the Win16 build.

int DIBObj::LoadRes(unsigned int hInstance, unsigned int resID)
{
    int retval;

    HGLOBAL hGlobal;
    // This pointer is valid only while the descriptor is locked.
    DIBRes *dibRes;

    if (!resID)
        return 0;

    // Win16 passes the unsigned descriptor ID as the low word of the name.
    if ((hGlobal = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)resID,
                         MAKEINTRESOURCE(RT_DIBOBJ)))) == 0)
        return 0;

    if ((dibRes = (DIBRes *)LockResource(hGlobal)) == 0)
        return 0;

    // A descriptor with no bitmap still supplies a destination.
    // A later call to LoadDIB can fill it without changing the layout.
    rect.left = x = dibRes->x;
    rect.top = y = dibRes->y;
    width = dibRes->width;
    height = dibRes->height;
    rect.right = dibRes->x + dibRes->width;
    rect.bottom = dibRes->y + dibRes->height;

    if (dibRes->bitmapRes > 0)
        LoadDIB(hInstance, (unsigned short)dibRes->bitmapRes, x, y, width, height);

    // Success describes the descriptor, even when LoadDIB failed.
    UnlockResource(hGlobal);
    retval = FreeResource(hGlobal);
    return 1;
}
