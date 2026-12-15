#ifndef OTWIN_GRAPHICS_SPRITE_BLITTER_RUNTIME_H
#define OTWIN_GRAPHICS_SPRITE_BLITTER_RUNTIME_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

struct Image;

struct tagBITMAPINFO;

typedef unsigned long AnimationTime;

#pragma pack(push, 1)
// ANIMATE.CPP. One indexed sprite sheet and its clipped update rectangle.
struct AnimationObject {
    // timeGetTime values in milliseconds. Elapsed time wraps at 32 bits.
    AnimationTime last_time_drawn;
    AnimationTime tic_delta;
    unsigned char* bits;
    unsigned short current_frame;
    unsigned short total_frames;
    unsigned short transparent_color;
    void* hbi;
    tagBITMAPINFO* bi;
    unsigned short direction;
    unsigned short id;
    short status;

    // Union of the old and new bounds, clipped to the background.
    short back_x;
    short back_y;
    unsigned short back_w;
    unsigned short back_h;

    // Current frame and the position of the last frame drawn.
    short x;
    short y;
    unsigned short width;
    unsigned short height;
    short old_x;
    short old_y;
    short endy;
    short depth;

    void SetCurrentFrame(unsigned short value) { current_frame = value; }
    void SetBits(unsigned char* value) { bits = value; }
    void SetDirection(short value) { direction = value; }
    void SetTransparentColor(unsigned short value) { transparent_color = value; }
    void SetTotalFrames(unsigned short value) { total_frames = value; }
    void SetStatus(short value) { status = value; }
    short GetStatus() const { return status; }
    void SetTicDelta(AnimationTime value) { tic_delta = value; }
    AnimationTime GetTicDelta() const { return tic_delta; }
    void SetId(short value) { id = value; }

    AnimationObject();
    ~AnimationObject();
    void DrawAnimationObject(
        void* screen_hDC,
        Image* background,
        const void* offscreen);
    void InitFrameBits();
    short GetPixel(short x_pos, short y_pos) const;
    void ClearOffscreen(
        Image* background,
        unsigned char* offscreen);
    void CopyObject(
        AnimationObject* ani,
        unsigned char* offscreen,
        Image* background);
};
#pragma pack(pop)

#endif
