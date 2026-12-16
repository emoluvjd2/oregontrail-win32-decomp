#ifndef OTWIN_RIVER_H
#define OTWIN_RIVER_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include <windows.h>
#include "../app/video_mode.h"

struct Image;
struct AnimationObject;

// RIVER.H. The draw order follows the slots in objects. A failed
// crossing can replace the wagon and send four objects downstream.
const int num_river_objects = 8;
const int left_bank_obj = 0;
const int right_bank_obj = 1;
const int crossing_obj = 2;
const int sinking_obj = 3;
const int ox_obj = 4;
const int corner_obj = 5;
const int barrel_obj = 6;
const int hat_obj = 7;

// The shared offscreen buffer holds the area to redraw, in bytes.
const long max_buffer_size = 55000L;

const unsigned int river_trans_color = 23;

// The first four values size and position the backdrop in the dialog.
// Each remaining pair gives one sprite frame's dimensions in pixels.
const int river_back_width = 300;
const int river_back_height = 177;
const unsigned int river_back_x = 59;
const unsigned int river_back_y = 1;
const int bank_width = 110;
const int bank_height = 74;
const int wagon_width = 109;
const int wagon_height = 69;
const int ox_width = 53;
const int ox_height = 24;
const int corner_width = 37;
const int corner_height = 19;
const int barrel_width = 32;
const int barrel_height = 27;
const int hat_width = 18;
const int hat_height = 14;

// The bank IDs identify the moving objects, separate from the
// resource numbers of their images.
const int right_bank_id = 100;
const int left_bank_id = 101;

// Frame counts for the crossing and sinking animations.
const int ford_phases = 4;
const int float_phases = 1;
const int ferry_phases = 1;
const int ford_sink_phases = 3;
const int float_sink_phases = 1;
const int ferry_sink_phases = 2;

struct RiverCrossClass {
    unsigned long aniTics;
    short outcome;
    short method;
    int state;
    int crossCount;
    int sinkCount;
    int sunkCount;
    PALETTEENTRY cycle[ScreenMode::kWaterColorCount];
    HGLOBAL hSoundRes;
    char* sndRes;
    HWND hLandmarkTitle;
    HGLOBAL hoffscreen;
    unsigned char* offscreen;
    HGLOBAL hrightBankBits;
    void* rightBankBits;
    HGLOBAL hleftBankBits;
    void* leftBankBits;
    HGLOBAL hcrossBits;
    void* crossBits;
    HGLOBAL hsinkBits;
    void* sinkBits;
    HGLOBAL hoxBits;
    HGLOBAL hcornerBits;
    HGLOBAL hbarrelBits;
    HGLOBAL hhatBits;
    void* oxBits;
    void* cornerBits;
    void* barrelBits;
    void* hatBits;
    Image* background;

    AnimationObject* objects[num_river_objects];

    int SetupAniObject(
        HINSTANCE hInstance,
        const void* resID,
        AnimationObject* aniObj,
        HGLOBAL* hbits,
        void* bits,
        int width,
        int height,
        int x,
        int y,
        int frameCount,
        int aniID);

    RiverCrossClass(
        HWND hDlg,
        short p_method,
        short p_outcome);

    void MoveDebris(unsigned long tics);
    void MoveFerryBreak(unsigned long tics);
    void MoveFerryOK(unsigned long tics);
    void MoveFloatOK(unsigned long tics);
    void MoveFloatTip(unsigned long tics);
    void MoveFordOK(unsigned long tics);
    void MoveFordSink(unsigned long tics);
    void MoveWagon(unsigned long tics);
    void SinkSound();
    void Stop();
    void RefreshObject(HDC hDC, int obj);
    void ShowWagon(void* hDC, unsigned long tics);
    ~RiverCrossClass();
    void Animate(HDC hDC, unsigned long tics);
    void Display(HDC hDC, unsigned long tics);
};

#endif
