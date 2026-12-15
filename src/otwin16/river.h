#ifndef OTWIN16_RIVER_H
#define OTWIN16_RIVER_H

#include "oregon.h"
#include "animate.h"

// RIVER.H. RiverModel has already chosen the outcome. The animation
// starts with the banks and the wagon. On a loss it replaces the wagon
// with a sinking sequence and can send four pieces of debris downstream.
//
// The indices below select entries in objects. The bank IDs identify
// the two banks when setting up an AnimationObject. They are separate
// from the bitmap resource numbers in riverobj.cpp.

const int num_river_objects = 8;
const int left_bank_obj = 0;
const int right_bank_obj = 1;
const int crossing_obj = 2;
const int sinking_obj = 3;
const int ox_obj = 4;
const int corner_obj = 5;
const int barrel_obj = 6;
const int hat_obj = 7;

const long max_buffer_size = 55000L;

const unsigned int river_trans_color = 23;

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

const int right_bank_id = 100;
const int left_bank_id = 101;

const int ford_phases = 4;
const int float_phases = 1;
const int ferry_phases = 1;
const int ford_sink_phases = 3;
const int float_sink_phases = 1;
const int ferry_sink_phases = 2;

// Each object holds its own frame index and time of last redraw.
class RiverCrossClass {
    unsigned long aniTics;
    int outcome, method, state, crossCount, sinkCount, sunkCount;
    tagPALETTEENTRY cycle[num_water_colors];
    unsigned int hSoundRes;
    signed char *sndRes;
    HWND hLandmarkTitle;
    unsigned int hoffscreen;
    signed char huge *offscreen;
    unsigned int hrightBankBits;
    signed char huge *rightBankBits;
    unsigned int hleftBankBits;
    signed char huge *leftBankBits;
    unsigned int hcrossBits;
    signed char huge *crossBits;
    unsigned int hsinkBits;
    signed char huge *sinkBits;
    unsigned int hoxBits, hcornerBits, hbarrelBits, hhatBits;
    signed char huge *oxBits, *cornerBits, *barrelBits, *hatBits;
    Image *background;
    AnimationObject *objects[num_river_objects];

public:
    void MoveDebris(unsigned long tics);
    void MoveFordOK(unsigned long tics);
    void MoveFordSink(unsigned long tics);
    void MoveFloatOK(unsigned long tics);
    void MoveFloatTip(unsigned long tics);
    void MoveFerryOK(unsigned long tics);
    void MoveFerryBreak(unsigned long tics);
    void MoveWagon(unsigned long tics);
    void RefreshObject(HDC hDC, int obj);
    int SetupAniObject(HINSTANCE hInstance, unsigned int resID, AnimationObject *aniObj,
                       unsigned int *hbits, signed char huge *bits, int width, int height,
                       int x, int y, int frameCount, int aniID);
    void SinkSound();
    void ShowWagon(HDC hDC, unsigned long tics);

    RiverCrossClass(HWND hDlg, short p_method, int p_outcome);
    ~RiverCrossClass();
    void Animate(HDC hDC, unsigned long tics);
    void Display(HDC hDC, unsigned long tics);
    void Stop();
};
typedef char RiverCrossSize[sizeof(RiverCrossClass) == 146 ? 1 : -1];

#endif
