// River-crossing scene construction and resource ownership.
#include "../app/main.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "river.h"
#include "rivmodel.h"
#include "../app/window_rect.h"
#include <string.h>
#include "../trail/landmark.h"

void OpenMCI(void* hWnd, const char* fileName);
void PlayMCI();

enum RiverImageId {
    kRiverBackground = 20022,
    kNearBank = 20023,
    kFarBank = 20024,
    kOxImage = 20018,
    kCornerImage = 20019,
    kBarrelImage = 20020,
    kHatImage = 20021
};

// Load the frame sheet into the sprite and return its resource handle
// through hbits. River sprites treat palette index 23 as transparent.
int RiverCrossClass::SetupAniObject(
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
    int aniID)
{
    *hbits = LoadResource(hInstance,
                          FindResourceA(hInstance, (LPCSTR)resID, RT_RCDATA));
    if (!*hbits) {
        return 0;
    }

    bits = LockResource(*hbits);
    aniObj->depth = 0;
    aniObj->height = (unsigned short)height;
    aniObj->SetBits(static_cast<unsigned char*>(bits));
    aniObj->SetCurrentFrame(0);
    aniObj->width = (unsigned short)width;
    aniObj->SetId((short)aniID);
    aniObj->SetTotalFrames((unsigned short)frameCount);
    aniObj->x = (short)x;
    aniObj->y = (short)y;
    aniObj->SetTicDelta(1);
    aniObj->SetTransparentColor(river_trans_color);
    aniObj->SetDirection(0);
    aniObj->InitFrameBits();
    return 1;
}

RiverCrossClass::RiverCrossClass(
    HWND hDlg,
    short p_method,
    short p_outcome)
{
    int oops;
    LPCSTR crossRes;
    char text[50];

    hoffscreen = 0;
    offscreen = 0;
    hrightBankBits = 0;
    hleftBankBits = 0;
    hcrossBits = 0;
    hsinkBits = 0;
    hoxBits = 0;
    hcornerBits = 0;
    hbarrelBits = 0;
    hhatBits = 0;
    background = 0;
    memset(objects, 0, sizeof(objects));

    hSoundRes = 0;

    GetPaletteEntries(Main::hPal, ScreenMode::kWaterCycleStart,
                      ScreenMode::kWaterColorCount, cycle);
    outcome = p_outcome;
    // A guide uses the ford or float animation chosen by the model.
    if (p_method == guide) {
        if (p_outcome < floatOK) {
            method = ford;
        } else {
            method = caulk;
        }
    } else {
        method = p_method;
    }

    oops = p_outcome == fordSink || p_outcome == fordTip ||
           p_outcome == floatTip || p_outcome == ferryBreak;

    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, max_buffer_size);
    offscreen = static_cast<unsigned char*>(GlobalLock(hoffscreen));
    background = new Image(
        Main::hInstance,
        river_back_width, river_back_height,
        MAKEINTRESOURCE(kRiverBackground));

    objects[right_bank_obj] = new AnimationObject;
    SetupAniObject(
        Main::hInstance,
        MAKEINTRESOURCE(kNearBank),
        objects[right_bank_obj],
        &hrightBankBits,
        rightBankBits,
        bank_width, bank_height,
        190, 103,
        1, right_bank_id);
    objects[right_bank_obj]->SetStatus(1);

    objects[left_bank_obj] = new AnimationObject;
    SetupAniObject(
        Main::hInstance,
        MAKEINTRESOURCE(kFarBank),
        objects[left_bank_obj],
        &hleftBankBits,
        leftBankBits,
        bank_width, bank_height,
        -230, -114,
        1, left_bank_id);
    if (oops != 0) {
        objects[left_bank_obj]->SetStatus(0);
    } else {
        objects[left_bank_obj]->SetStatus(1);
    }

    if (method == ford) {
        crossCount = ford_phases;
        sinkCount = ford_sink_phases;
        crossRes = MAKEINTRESOURCE(20015);
    } else if (method == ferry) {
        crossCount = ferry_phases;
        sinkCount = ferry_sink_phases;
        crossRes = MAKEINTRESOURCE(20012);
    } else {
        crossCount = float_phases;
        sinkCount = 2;
        crossRes = MAKEINTRESOURCE(20010);
    }

    AnimationObject* wagon = new AnimationObject;
    objects[crossing_obj] = wagon;
    SetupAniObject(
        Main::hInstance,
        crossRes,
        wagon,
        &hcrossBits,
        crossBits,
        wagon_width, wagon_height,
        136, 71,
        crossCount,
        0);
    objects[crossing_obj]->SetStatus(1);

    // Only a failed crossing needs the second sprite sheet.
    if (oops != 0) {
        LPCSTR sinkRes;
        if (outcome == fordSink || outcome == fordTip) {
            sinkCount = ford_sink_phases;
            sinkRes = MAKEINTRESOURCE(20016);
        } else if (outcome == ferryBreak) {
            sinkCount = ferry_sink_phases;
            sinkRes = MAKEINTRESOURCE(20013);
        } else {
            sinkCount = float_sink_phases;
            sinkRes = MAKEINTRESOURCE(20011);
        }

        AnimationObject* sinking = new AnimationObject;
        objects[sinking_obj] = sinking;
        SetupAniObject(
            Main::hInstance,
            sinkRes,
            sinking,
            &hsinkBits,
            sinkBits,
            wagon_width, wagon_height,
            136, 71,
            sinkCount,
            0);
        objects[sinking_obj]->SetStatus(0);

        objects[ox_obj] = new AnimationObject;
        SetupAniObject(
            Main::hInstance,
            MAKEINTRESOURCE(kOxImage),
            objects[ox_obj],
            &hoxBits,
            oxBits,
            ox_width, ox_height,
            0, 0, 1, 0);
        objects[ox_obj]->SetStatus(0);

        objects[corner_obj] = new AnimationObject;
        SetupAniObject(
            Main::hInstance,
            MAKEINTRESOURCE(kCornerImage),
            objects[corner_obj],
            &hcornerBits,
            cornerBits,
            corner_width, corner_height,
            0, 0, 1, 0);
        objects[corner_obj]->SetStatus(0);

        objects[barrel_obj] = new AnimationObject;
        SetupAniObject(
            Main::hInstance,
            MAKEINTRESOURCE(kBarrelImage),
            objects[barrel_obj],
            &hbarrelBits,
            barrelBits,
            barrel_width, barrel_height,
            0, 0, 1, 0);
        objects[barrel_obj]->SetStatus(0);

        objects[hat_obj] = new AnimationObject;
        SetupAniObject(
            Main::hInstance,
            MAKEINTRESOURCE(kHatImage),
            objects[hat_obj],
            &hhatBits,
            hatBits,
            hat_width, hat_height,
            0, 0, 1, 0);
        objects[hat_obj]->SetStatus(0);
    }

    // Inset the text origin and leave a three-pixel margin on its size.
    memset(text, 0, sizeof(text));
    RECT titleRect = {57, 176, 359, 200};
    LoadStringA(
        Main::hSuppInst,
        (CLandmark::landmark->landmarkID + 13) * 16,
        text,
        sizeof text - 1);
    hLandmarkTitle = CreateWindowExA(
        0,
        "STATIC",
        text,
        WS_CHILD | SS_CENTER,
        titleRect.left + 3,
        titleRect.top + 3,
        Width(titleRect) - 3,
        Height(titleRect) - 3,
        hDlg,
        (HMENU)-1,
        Main::hInstance,
        0);

    if (Main::cdROMversion != 0 && Main::soundOn != 0) {
        static char crossing_wave[] = "crssingw.wav";
        OpenMCI(
            hDlg,
            crossing_wave);
        PlayMCI();
    }
}

void CloseMCI();

// Release the scenery and crossing sprites. The optional debris objects
// are allocated together, so the ox marks the presence of the whole set.
RiverCrossClass::~RiverCrossClass()
{
    if (Main::cdROMversion != 0) {
        CloseMCI();
    }

    // The CD recording and the sound resource have separate lifetimes.
    // The latter can still be held after the recording stops.
    if (hSoundRes != 0) {
        FreeResource(hSoundRes);
    }

    if (hoffscreen != 0) {
        GlobalUnlock(hoffscreen);
        GlobalFree(hoffscreen);
    }

    delete background;

    if (hrightBankBits != 0) {
        FreeResource(hrightBankBits);
    }

    delete objects[right_bank_obj];

    if (hleftBankBits != 0) {
        FreeResource(hleftBankBits);
    }

    delete objects[left_bank_obj];

    if (hcrossBits != 0) {
        FreeResource(hcrossBits);
    }

    delete objects[crossing_obj];

    if (hsinkBits != 0) {
        FreeResource(hsinkBits);
    }

    delete objects[sinking_obj];

    // The debris images and their animation objects have separate
    // allocation checks. Each group uses its ox entry as the guard.
    if (hoxBits != 0) {
        FreeResource(hoxBits);
        FreeResource(hcornerBits);
        FreeResource(hbarrelBits);
        FreeResource(hhatBits);
    }

    if (objects[ox_obj]) {
        delete objects[ox_obj];
        delete objects[corner_obj];
        delete objects[barrel_obj];
        delete objects[hat_obj];
    }

    DestroyWindow(hLandmarkTitle);
}
