#ifndef OTWIN_RIVER_H
#define OTWIN_RIVER_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include <windows.h>

#include <stddef.h>
struct Image;
struct AnimationObject;

#pragma pack(push, 1)

struct RiverCrossClass {
    unsigned long aniTics;
    short outcome;
    short method;
    int state;
    int crossCount;
    int sinkCount;
    int sunkCount;
    PALETTEENTRY cycle[8];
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

    // The draw order follows the original RIVER.CPP object indices.
    enum SpriteSlot {
        left_bank_obj,
        right_bank_obj,
        crossing_obj,
        sinking_obj,
        ox_obj,
        corner_obj,
        barrel_obj,
        hat_obj,
        num_river_objects
    };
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
#pragma pack(pop)

typedef char RiverSpriteCheck[offsetof(RiverCrossClass, objects) == 0x90 ? 1 : -1];
typedef char RiverBackgroundCheck[offsetof(RiverCrossClass, background) == 0x8c ? 1 : -1];
typedef char RiverCaptionCheck[offsetof(RiverCrossClass, hLandmarkTitle) == 0x40 ? 1 : -1];

typedef char RiverCrossClassSize[
    sizeof(RiverCrossClass) == 0xb0 ? 1 : -1];

#endif
