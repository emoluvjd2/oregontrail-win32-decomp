#ifndef OTWIN16_OTCTRL_H
#define OTWIN16_OTCTRL_H

#include "oregon.h"

// OTCTRL.H. The dialog resources store positions and sizes in pixels.
// RECT uses right and bottom edges instead. Each loader converts its
// descriptor when it locks the resource, then releases the descriptor.
// A bitmap's pixel data has a separate lifetime.

enum {
    RT_RAISEDPANEL = 2010,
    RT_DIBOBJ = 2002
};

// The same four signed words describe a panel and the destination of a
// bitmap. They are stored in the order used by the resource compiler.

struct RaisedPanelRes {
    int x, y;
    int width, height;
};
typedef char PanelResSize[sizeof(RaisedPanelRes) == 8 ? 1 : -1];

// Display draws the edge, highlight and shadow inside this rectangle.
class RaisedPanel {
public:
    // Dialogs use this rectangle to fill the interior before Display
    // draws the bevel. Travel also uses it to position weather text.
    // Display places the dark outer edges at rect.right and
    // rect.bottom and the inner strokes two pixels inward.
    tagRECT rect;

    // Raised panels can come from a resource or from coordinates.
    // The resource contains x, y, width and height. LoadRes adds the
    // width and height to the origin to form the lower right corner.
    // Dialogs can also start with the empty panel and set its
    // rectangle when they lay out the surrounding controls.
    // A panel starts with an empty rectangle if no descriptor is
    // supplied or the resource cannot be loaded.
    RaisedPanel();
    RaisedPanel(unsigned int hInstance, unsigned int resID);

    // Dialogs can also place a panel directly from their own layout.
    RaisedPanel(int x, int y, int width, int height);

    // Drawing uses the current palette and restores the original pen.

    void Display(HDC hDC);

    // Failure leaves an existing rectangle unchanged.
    int LoadRes(unsigned int hInstance, unsigned int resID);
};
typedef char PanelSize[sizeof(RaisedPanel) == 8 ? 1 : -1];

// The CD records include OTStaticText and both button classes even
// though the linker kept no bodies for their methods. The declarations
// follow the recorded overloads and return types. Parameter names for
// these controls are descriptive where the names did not survive.
//
// WelcomeWindow contains a complete OTStaticText as its header. The
// control stores the font description by value. Only its text is held
// through a handle and a pointer.

class OTStaticText {
    int maxTextLength;

    HGLOBAL hText;
    signed char *text;

    unsigned int alignment;
    LOGFONT font;
    RECT rect;

public:
    OTStaticText();
    OTStaticText(unsigned int hInstance, unsigned int resID);
    ~OTStaticText();

    void Display(HDC hDC);

    // GetText and SetText both take a writable character pointer.
    void GetText(signed char *buffer, int length);
    int LoadRes(unsigned int hInstance, unsigned int resID);
    int SetText(signed char *buffer, int length);
};
typedef char StaticTextSize[sizeof(OTStaticText) == 68 ? 1 : -1];

// A descriptor with a zero bitmap ID still supplies a destination
// rectangle. Otherwise bitmapRes identifies the RCDATA containing
// the pixels, independent of the ID of this descriptor.
struct DIBRes {
    int x, y;
    int width, height;

    unsigned int bitmapRes;
};

// The header and palette index table are built in memory. The pixels
// stay in the locked resource until replacement or destruction.
class DIBObj {
    // The bitmap header and the pixels have different owners.
    // Free the header with GlobalFree and the resource with
    // FreeResource. Keep both handles until the next LoadDIB
    // or until the object is destroyed.
    unsigned int hbi;
    unsigned int hbits;

    // The header is followed by 256 WORD palette indices. A bitmap
    // can span several 64K segments, hence the huge pixel pointer.
    tagBITMAPINFOHEADER far *bi;
    unsigned char huge *dibBits;

public:
    // Keep the drawing origin and dimensions as well as the rectangle.
    // The splash screen can clip width or height and move just one edge.
    int x;
    int y;
    int width;
    int height;
    tagRECT rect;

    // A default object has no bitmap. LoadRes supplies the origin
    // and selects the bitmap to draw there.
    DIBObj();
    DIBObj(unsigned int hInstance, unsigned int resID);

    ~DIBObj();

    // Offsets select the source pixels. A horizontal read crossing
    // the right edge continues at the left edge of the bitmap.
    int Display(HDC hDC, int xOffset = 0, int yOffset = 0);

    // Supplying both dimensions replaces the destination rectangle.
    // Otherwise the object retains the dimensions already loaded.
    int LoadDIB(unsigned int hInstance, unsigned int resID,
                int ix, int iy,
                int iwidth, int iheight);

    // LoadRes reads a DIBRes. Its bitmap ID is the resource passed
    // on to LoadDIB, which expects raw pixel data.
    int LoadRes(unsigned int hInstance, unsigned int resID);

    // Only this declaration of the alternate display routine survives.
    int QDisplay(HDC hDC);
};
typedef char DIBSize[sizeof(DIBObj) == 28 ? 1 : -1];

// A button owns the three images for its normal, pressed and disabled
// states. Its own rectangle is separate from each image's destination.
//
// The button class describes the control. Several game dialogs instead
// draw their own button bitmaps directly in response to WM_DRAWITEM.
class CBtnClass {
    // The handle and control ID are separate words. The handle
    // precedes the images and the ID follows the last image.
    HWND hButton;

    DIBObj dibButtonUp;
    DIBObj dibButtonDown;
    DIBObj dibButtonDimmed;

    unsigned int id;
    RECT rect;

    // Pressed state and availability occupy independent words.
    int up;
    int enabled;

public:
    CBtnClass();

    // The recorded signature uses three unsigned words. Without a
    // call site the order of handles and IDs cannot be recovered.
    CBtnClass(unsigned int, unsigned int, unsigned int);

    ~CBtnClass();

    void Enable(int state);

    int LoadRes(unsigned int hInstance, unsigned int resID);

    // Compare the group methods below. Each of these calls takes
    // one fewer argument when it addresses a single button.
    void ShowBtn(int);
    void ShowPosition(int);
    void ShowClick();

    // A Windows mouse message packs coordinates in a long. The
    // cursor test expects a pointer to a point with two signed words.
    int CursorOverButton(tagPOINT *point);
};
typedef char ButtonSize[sizeof(CBtnClass) == 100 ? 1 : -1];

// A group is a window. Its buttons are separate objects reached through
// an array of 255 far pointers, 1,020 bytes in the large memory model.
// The count records how many slots the group uses. Its class name and
// registration flag belong to the window class and occupy no slots.
class CBtnGroupClass : public Window {
    // Borland records a 20-byte class name even though no storage was linked.
    static signed char szClassName[20];
    int style, numButtons;
    CBtnClass *cBtns[255];
    void DrawButton(int, int, int);
    static int registered;
    RECT rect;

public:
    static void Register();
    CBtnGroupClass(unsigned int, unsigned int, unsigned int);
    ~CBtnGroupClass();

    void Display();
    void Enable(int, int);
    virtual long LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam);

    void SetBtn(unsigned int, int, unsigned int);
    void ShowBtn(int, int);
    void ShowPosition(int, int);
    void ShowClick(int);
};
typedef char ButtonGroupSize[sizeof(CBtnGroupClass) == 1036 ? 1 : -1];

// Dialog control IDs and paired bitmap IDs come from the resources.
// The names describe the controls and the two states of each button.
enum { kPlay = 0x132, kStop = 0x133 };

enum DialogBitmapID {
    kOKUp = 0x2826,
    kOKDown = 0x2827,
    kCancelUp = 0x2828,
    kCancelDown = 0x2829,
    kPlayUp = 0x282c,
    kPlayDown = 0x282d,
    kStopUp = 0x282e,
    kStopDown = 0x282f,
    kPreviousUp = 0x2830,
    kPreviousDown = 0x2831,
    kNextUp = 0x2832,
    kNextDown = 0x2833,
    kContentsUp = 0x2834,
    kContentsDown = 0x2835,
    kYesUp = 0x2849,
    kYesDown = 0x284a,
    kNoUp = 0x284b,
    kNoDown = 0x284c
};

#endif
