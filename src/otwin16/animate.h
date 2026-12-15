#ifndef OTWIN16_ANIMATE_H
#define OTWIN16_ANIMATE_H

#include <windows.h>

// ANIMATE.H. The background and sprite sheets use one palette index per
// pixel. Rows run from bottom to top and start on four-byte boundaries.
// The background can span 64K segments. The sprite sheet fits in one.
//
// Each object owns a bitmap header followed by 256 WORD palette indices.
// DrawImage and InitFrameBits fill the table with the indices 0 through
// 255 for StretchDIBits with DIB_PAL_COLORS.
typedef char BitmapHeaderSize[sizeof(tagBITMAPINFOHEADER) == 40 ? 1 : -1];

// An Image supplies the background pixels and the screen origin for
// the animation. The About dialog supplies only the origin and size.
class Image {
    friend class AnimationObject;

    // The animation code reads the pixels while the handle is locked.
    HGLOBAL hbits;
    signed char huge *bits;
    HGLOBAL hbi;
    LPBITMAPINFOHEADER bi;

public:
    unsigned int height, width;
    int x, y;
    Image(HINSTANCE hInstance, unsigned int w, unsigned int h, unsigned int ResID);
    ~Image();
#ifdef OTWIN_GROUPED
    signed char huge *GetImagePtr() { return bits; }
#else
    signed char huge *GetImagePtr();
#endif

    // DrawImage saves x1 and y1 for subsequent sprite updates.
    void DrawImage(HDC screen_hDC, unsigned int x1, unsigned int y1);
};

// The scene owns the sprite sheet passed to SetBits. Several objects
// may draw different frames from the same sheet.
//
// ClearOffscreen restores the background beneath the old and new positions,
// clipping to the image edges. CopyObject redraws each overlapping sprite
// in that rectangle. Its ani argument identifies the object that moved.
// DrawAnimationObject displays the result and saves the new position.
class AnimationObject {
    // Frame timing and the sprite sheet survive changes of position.

    unsigned long last_time_drawn, tic_delta;
    signed char huge *bits;
    unsigned int current_frame, total_frames, transparent_color;
    HGLOBAL hbi;
    LPBITMAPINFOHEADER bi;
    unsigned int direction, id, status;

    // Clipped update rectangle relative to the background.
    int back_x, back_y;
    unsigned int back_w, back_h;

public:
    // The sprite itself can extend beyond any edge of the background.
    int x, y;
    unsigned int width, height;
    int old_x, old_y;

    // Rafting stores the lane index in endy. It selects a pair
    // of horizontal endpoints for the path of each obstacle.
    int endy, depth;

    AnimationObject();
    ~AnimationObject();
#ifdef OTWIN_GROUPED
    unsigned int GetTicDelta() { return (unsigned int)tic_delta; }
    void SetTicDelta(unsigned int tic) { tic_delta = tic; }
    void SetCurrentFrame(unsigned int frame) { current_frame = frame; }
    unsigned int GetCurrentFrame() { return current_frame; }
    unsigned int GetTotalFrames() { return total_frames; }
    void SetTotalFrames(unsigned int frames) { total_frames = frames; }
    void SetTransparentColor(unsigned int color) { transparent_color = color; }
    unsigned int GetTransparentColor() { return transparent_color; }
    void SetLastTimeDrawn(unsigned long time) { last_time_drawn = time; }
    unsigned long GetLastTimeDrawn() { return last_time_drawn; }

    inline void DrawAnimationObject(HDC screen_hDC, Image &background, signed char huge *offscreen);
    void InitFrameBits();
    void ClearOffscreen(Image &background, signed char huge *offscreen);
    void SetDirection(unsigned int dir) { direction = dir; }
    unsigned int GetDirection() { return direction; }

    void CopyObject(AnimationObject &ani, signed char huge *offscreen, Image &background);

    void SetId(unsigned int i) { id = i; }
    unsigned int GetId() { return id; }
    unsigned int GetStatus() { return status; }
    void SetStatus(unsigned int s) { status = s; }
    void SetBits(signed char huge *ptr) { bits = ptr; }
    inline int GetPixel(int x_pos, int y_pos);
    int GetDepth() { return depth; }
    void SetDepth(int d) { depth = d; }
#else
    // Standalone animation and hunting units supply these methods out of line.
    unsigned int GetTicDelta();
    void SetTicDelta(unsigned int tic);
    void SetCurrentFrame(unsigned int frame);
    unsigned int GetCurrentFrame();
    unsigned int GetTotalFrames();
    void SetTotalFrames(unsigned int frames);
    void SetTransparentColor(unsigned int color);
    unsigned int GetTransparentColor();
    void SetLastTimeDrawn(unsigned long time);
    unsigned long GetLastTimeDrawn();

    void DrawAnimationObject(HDC screen_hDC, Image &background, signed char huge *offscreen);
    void InitFrameBits();
    void ClearOffscreen(Image &background, signed char huge *offscreen);
    void SetDirection(unsigned int dir);
    unsigned int GetDirection();

    void CopyObject(AnimationObject &ani, signed char huge *offscreen, Image &background);

    void SetId(unsigned int i);
    unsigned int GetId();
    unsigned int GetStatus();
    void SetStatus(unsigned int s);
    void SetBits(signed char huge *ptr);
    int GetPixel(int x_pos, int y_pos);
    int GetDepth();
    void SetDepth(int d);
#endif
};

typedef char ImageSize[sizeof(Image) == 20 ? 1 : -1];
typedef char AnimationSize[sizeof(AnimationObject) == 54 ? 1 : -1];

#endif
