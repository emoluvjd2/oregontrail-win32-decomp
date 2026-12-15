#include "river.h"
#include "gamevars.h"
#include "landmark.h"
#include "trail/route.h"
#include "oregon.h"
#include "rivmodel.h"
#include <string.h>
#ifndef OTWIN_GROUPED
#include "river/river_images.h"
#endif
// Choose the bank, wagon and accident frames for the crossing. The oops flag
// marks an outcome that needs a separate sinking sequence.
RiverCrossClass::RiverCrossClass(HWND hDlg, short p_method, int p_outcome)
{
    int oops;
    signed char text[50];
    RECT titleRect;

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
    memset(objects, 0, sizeof objects);
    hSoundRes = 0;

    // Save the water colors before setting up the crossing.
    // The animation owns a copy in the cycle array.
    GetPaletteEntries(Main::hPal, clr_water_cycle, num_water_colors, cycle);

    // A guide can lead either a ford or a float. The recorded
    // outcome tells us which animation to use.
    outcome = p_outcome;
    if (p_method == guide)
        if (outcome < floatOK)
            method = ford;
        else
            method = caulk;
    else
        method = p_method;

    // These four outcomes switch from the crossing image to a wreck.
    if (outcome == fordSink || outcome == fordTip ||
        outcome == floatTip || outcome == ferryBreak)
        oops = 1;
    else
        oops = 0;

    // The largest image defines the size of this shared work area.
    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, max_buffer_size);
    offscreen = (signed char huge *)GlobalLock(hoffscreen);

    // The two banks scroll across a stationary background.
    background = new Image(Main::hInstance,
                           river_back_width, river_back_height,
                           kRiverBackground);


    objects[right_bank_obj] = new AnimationObject;
    SetupAniObject(Main::hInstance, kNearBank, objects[right_bank_obj],
                   &hrightBankBits, rightBankBits,
                   bank_width, bank_height,
                   190, 103,
                   1, right_bank_id);
    objects[right_bank_obj]->SetStatus(1);

    objects[left_bank_obj] = new AnimationObject;
    SetupAniObject(Main::hInstance, kFarBank, objects[left_bank_obj],
                   &hleftBankBits, leftBankBits,
                   bank_width, bank_height, -230, -114,
                   1, left_bank_id);
    if (oops)
        objects[left_bank_obj]->SetStatus(0);
    else
        objects[left_bank_obj]->SetStatus(1);

    // Hide the far bank during a crossing accident.
    unsigned int crossRes;
    if (method == ford) {
        crossCount = ford_phases;
        sinkCount = ford_sink_phases;
        crossRes = kFord;
    } else if (method == ferry) {
        crossCount = ferry_phases;
        sinkCount = ferry_sink_phases;
        crossRes = kFerry;
    } else {
        crossCount = float_phases;
        sinkCount = 2;
        crossRes = kFloat;
    }
    objects[crossing_obj] = new AnimationObject;
    SetupAniObject(Main::hInstance, crossRes, objects[crossing_obj],
                   &hcrossBits, crossBits,
                   wagon_width, wagon_height,
                   136, 71,
                   crossCount, 0);
    objects[crossing_obj]->SetStatus(1);

    // Only an accident needs the second set of wagon frames.
    if (oops) {
        unsigned int sinkRes = 0;
        if (outcome == fordSink || outcome == fordTip) {
            sinkCount = ford_sink_phases;
            sinkRes = kFordSink;
        } else if (outcome == ferryBreak) {
            sinkCount = ferry_sink_phases;
            sinkRes = kFerryBreak;
        } else {
            sinkCount = float_sink_phases;
            sinkRes = kFloatTip;
        }
        objects[sinking_obj] = new AnimationObject;
        SetupAniObject(Main::hInstance, sinkRes, objects[sinking_obj],
                       &hsinkBits, sinkBits,
                       wagon_width, wagon_height,
                       136, 71,
                       sinkCount, 0);
        objects[sinking_obj]->SetStatus(0);

        objects[ox_obj] = new AnimationObject;
        SetupAniObject(Main::hInstance, kOxImage, objects[ox_obj],
                       &hoxBits, oxBits,
                       ox_width, ox_height, 0, 0, 1, 0);
        objects[ox_obj]->SetStatus(0);

        objects[corner_obj] = new AnimationObject;
        SetupAniObject(Main::hInstance, kCornerImage, objects[corner_obj],
                       &hcornerBits, cornerBits,
                       corner_width, corner_height, 0, 0, 1, 0);
        objects[corner_obj]->SetStatus(0);

        objects[barrel_obj] = new AnimationObject;
        SetupAniObject(Main::hInstance, kBarrelImage, objects[barrel_obj],
                       &hbarrelBits, barrelBits,
                       barrel_width, barrel_height, 0, 0, 1, 0);
        objects[barrel_obj]->SetStatus(0);

        objects[hat_obj] = new AnimationObject;
        SetupAniObject(Main::hInstance, kHatImage, objects[hat_obj],
                       &hhatBits, hatBits,
                       hat_width, hat_height, 0, 0, 1, 0);
        objects[hat_obj]->SetStatus(0);
    }

    // Place the current landmark name along the bottom of the scene.
    memset(text, 0, sizeof text);
    titleRect.left = 57;
    titleRect.top = 176;
    titleRect.right = 359;
    titleRect.bottom = 200;
    LoadString(Main::hSuppInst, Route::landmark->GetName(), text, sizeof text - 1);
    hLandmarkTitle = CreateWindow("STATIC", text, WS_CHILD | SS_CENTER,
        titleRect.left + 3,
        titleRect.top + 3,
        Width(titleRect) - 3,
        Height(titleRect) - 3,
        hDlg, (HMENU)-1,
        Main::hInstance, 0);

    // The CD recording plays for the duration of the crossing.
    if (Main::cdROMversion && Main::soundOn) {
        OpenMCI(hDlg, "crssingw.wav");
        PlayMCI();
    }
}

// The constructor clears every optional handle before setup.
// A crossing without an accident has no wreck or debris resources.
// Release the locked bits separately from the animation objects
// which refer to them.
RiverCrossClass::~RiverCrossClass()
{
    // Close the CD track before releasing the sinking effect.
    if (Main::cdROMversion)
        CloseMCI();
    if (hSoundRes) {
        UnlockResource(hSoundRes);
        FreeResource(hSoundRes);
    }

    // The scratch area uses global memory.
    if (hoffscreen) {
        GlobalUnlock(hoffscreen);
        GlobalFree(hoffscreen);
    }

    // The background image owns its own bitmap.
    if (background)
        delete background;

    // Each bank has one resource and one display object.
    if (hrightBankBits) {
        UnlockResource(hrightBankBits);
        FreeResource(hrightBankBits);
    }
    if (objects[right_bank_obj])
        delete objects[right_bank_obj];

    // The left bank uses the same ownership rules.
    if (hleftBankBits) {
        UnlockResource(hleftBankBits);
        FreeResource(hleftBankBits);
    }
    if (objects[left_bank_obj])
        delete objects[left_bank_obj];

    // The wagon uses the ordinary frames first.
    if (hcrossBits) {
        UnlockResource(hcrossBits);
        FreeResource(hcrossBits);
    }
    if (objects[crossing_obj])
        delete objects[crossing_obj];

    // The wreck has a separate frame count.
    if (hsinkBits) {
        UnlockResource(hsinkBits);
        FreeResource(hsinkBits);
    }
    if (objects[sinking_obj])
        delete objects[sinking_obj];

    // All four pieces of debris are allocated together.
    if (hoxBits) {
        UnlockResource(hoxBits);
        FreeResource(hoxBits);
        UnlockResource(hcornerBits);
        FreeResource(hcornerBits);
        UnlockResource(hbarrelBits);
        FreeResource(hbarrelBits);
        UnlockResource(hhatBits);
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

// Load the frames and attach them to an existing animation object.
// The caller keeps the resource handle for cleanup. The bits argument
// is passed by value. Borland 3.1 needs the 286 setting for this method.
#pragma option -2
int RiverCrossClass::SetupAniObject(HINSTANCE hInstance, unsigned int resID,
    AnimationObject *aniObj,
    unsigned int *hbits, signed char huge *bits,
    int width, int height,
    int x, int y, int frameCount, int aniID)
{
    if ((*hbits = LoadResource(hInstance,
            FindResource(hInstance, MAKEINTRESOURCE(resID),
                         RT_RCDATA))) == 0)
        return 0;

    bits = (signed char huge *)LockResource(*hbits);

    aniObj->SetDepth(0);
    aniObj->SetBits(bits);
    aniObj->width = width;
    aniObj->height = height;
    aniObj->SetTotalFrames(frameCount);
    aniObj->SetCurrentFrame(0);
    aniObj->SetTransparentColor(river_trans_color);
    aniObj->SetTicDelta(1);
    aniObj->SetId(aniID);
    aniObj->y = y;
    aniObj->x = x;
    aniObj->SetDirection(0);
    aniObj->InitFrameBits();

    return 1;
}
#pragma option -3
