// Draw the crossing chosen by the river model.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"


#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "animate.h"
#include "rivmodel.h"
#include "river.h"
// RIVER.CPP. Animate the crossing outcome already chosen by the river model.

// The wagon image depends on both the crossing method and its outcome.
enum RiverImageId {
    kFloat = 20010, kFloatTip, kFerry, kFerryBreak,
    kFord = 20015, kFordSink,
    kOxImage = 20018, kCornerImage, kBarrelImage, kHatImage,
    kRiverBackground, kNearBank, kFarBank
};

void RiverCrossClass::Animate(HDC hDC, unsigned long tics)
{
    // The grass color occupies the low three bytes of a palette entry.
    tagPALETTEENTRY *palEntry;
    unsigned long color;

    // Snow takes precedence over both grass colors.
    if (usergame->GetAccumsnow() > 0)
    {
        color = cr_snow;
    } else if (usergame->GetAccumrain() > 20)
    {
        color = cr_green_grass;
    } else
    {
        color = cr_brown_grass;
    }

    palEntry = (tagPALETTEENTRY *)&color;
    palEntry->peFlags = PC_RESERVED;

    // The CD sets the flag locally without writing the palette here.
    // The banks scroll toward the lower right as the wagon moves
    // upstream on the screen.
    objects[right_bank_obj]->x += 2;
    objects[right_bank_obj]->y++;
    objects[left_bank_obj]->x += 2;
    objects[left_bank_obj]->y++;
    MoveWagon(tics);

    // Paint the banks before the moving objects can overlap them.
    RefreshObject(hDC, right_bank_obj);
    RefreshObject(hDC, left_bank_obj);
    ShowWagon(hDC, tics);
}

// Start with the landmark title and the full river background.
// Animate then draws the banks and the wagon at their first positions.

void RiverCrossClass::Display(HDC hDC, unsigned long tics)
{
    ShowWindow(hLandmarkTitle, SW_SHOW);

    // The river picture starts just to the right of the controls.
    background->DrawImage(hDC, river_back_x, river_back_y);

    // Use the caller's tick so a repaint preserves the crossing phase.
    Animate(hDC, tics);
}

// The ox and debris drift apart. The hat appears one step later.
// Move every other tick. The pieces start at the sinking wagon and
// separate vertically while the ox moves to the left.
void RiverCrossClass::MoveDebris(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[ox_obj]->x -= 2;
        if (!objects[corner_obj]->GetStatus()) {
            objects[corner_obj]->SetStatus(1);
            objects[corner_obj]->x = objects[sinking_obj]->x;
            objects[corner_obj]->y = objects[sinking_obj]->y;
            objects[barrel_obj]->SetStatus(1);
            objects[barrel_obj]->x = objects[sinking_obj]->x;
            objects[barrel_obj]->y = objects[sinking_obj]->y;
        } else {
            --objects[corner_obj]->y;
            ++objects[barrel_obj]->y;
            if (!objects[hat_obj]->GetStatus()) {
                objects[hat_obj]->SetStatus(1);
                objects[hat_obj]->x = objects[sinking_obj]->x;
                objects[hat_obj]->y = objects[sinking_obj]->y;
            } else {
                ++objects[hat_obj]->x;
            }
        }
    }
}

// The ferry approaches the center of the river, breaks up and sinks.
// Continue moving the wreck as its frames advance. Once the last
// frame disappears, wait for an ox to surface.
void RiverCrossClass::MoveFerryBreak(unsigned long tics)
{  // Each even tick advances just one stage of the crossing.
    if (tics % 2 == 0) {
        if (objects[crossing_obj]->GetStatus() == 1)
        {  // Keep moving until the center of the ferry has crossed both midlines.
            if (objects[crossing_obj]->x + objects[crossing_obj]->width / 2 > background->width / 2 ||
                objects[crossing_obj]->y + objects[crossing_obj]->height / 2 > background->height / 2)
            {
                objects[crossing_obj]->x -= 2;
                --objects[crossing_obj]->y;
            } else
            {  // Start the breakup at the ferry's last position.
                objects[crossing_obj]->SetStatus(0);
                objects[sinking_obj]->SetStatus(1);
                objects[sinking_obj]->x = objects[crossing_obj]->x;
                objects[sinking_obj]->y = objects[sinking_obj]->y;
                if (Main::soundOn)
                    SinkSound();
            }
        } else if (objects[sinking_obj]->GetStatus() == 1)
        {  // The wreck drifts at the same speed while the breakup frames play.
            objects[sinking_obj]->x -= 2;
            --objects[sinking_obj]->y;
            if (objects[sinking_obj]->GetCurrentFrame() <
                objects[sinking_obj]->GetTotalFrames() - 1) {
                objects[sinking_obj]->SetCurrentFrame(
                    objects[sinking_obj]->GetCurrentFrame()
                    + 1);
            } else
            {
                objects[sinking_obj]->SetStatus(0);
            }
        } else
        if (!objects[ox_obj]->GetStatus() && tics % 4 == 0)
        {  // Once the ox appears the next update switches to MoveDebris.
            objects[ox_obj]->SetStatus(1);
            objects[ox_obj]->x = objects[sinking_obj]->x;
            objects[ox_obj]->y = objects[sinking_obj]->y;
        }
    }
}

// The intact ferry and floating wagon take the same path.
// Both move every other tick, one pixel up for every two to the left.
// Borland emits a separate method for each crossing.
void RiverCrossClass::MoveFerryOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

// A caulked wagon floats across without changing its frame.
// The moving banks provide the rest of the motion.

void RiverCrossClass::MoveFloatOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

// A floating wagon tips halfway across the picture.
// The tipped image stays visible for one step. On a later
// multiple of four ticks the ox takes its place.
void RiverCrossClass::MoveFloatTip(unsigned long tics)
{
    if (tics % 2 == 0) {
        if (objects[crossing_obj]->GetStatus() == 1)
        {
            if (objects[crossing_obj]->x + objects[crossing_obj]->width / 2 > background->width / 2 ||
                objects[crossing_obj]->y + objects[crossing_obj]->height / 2 > background->height / 2)
            {
                objects[crossing_obj]->x -= 2;
                --objects[crossing_obj]->y;
            } else
            {
                objects[crossing_obj]->SetStatus(0);
                objects[sinking_obj]->SetStatus(1);
                objects[sinking_obj]->x = objects[crossing_obj]->x;
                objects[sinking_obj]->y = objects[sinking_obj]->y;
                if (Main::soundOn)
                    SinkSound();
            }
        } else if (objects[sinking_obj]->GetStatus() == 1)
        {
            objects[sinking_obj]->SetStatus(0);
        } else
        if (!objects[ox_obj]->GetStatus() && tics % 4 == 0)
        {
            objects[ox_obj]->SetStatus(1);
            objects[ox_obj]->x = objects[sinking_obj]->x;
            objects[ox_obj]->y = objects[sinking_obj]->y;
        }
    }
}

// The team wades in and climbs out on the opposite side.
// Move it every second tick. Change the immersion frame only
// every fourth tick, reversing the sequence on the far side.
void RiverCrossClass::MoveFordOK(unsigned long tics)
{
    const int fordTics = 4;

    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
        if (objects[crossing_obj]->x + objects[crossing_obj]->width > background->width / 2 ||
            objects[crossing_obj]->y + objects[crossing_obj]->height > background->height / 2)
        {
            // The wagon is still entering the water.
            if (tics % fordTics == 0 &&
                objects[crossing_obj]->GetCurrentFrame() < ford_phases - 1)
                objects[crossing_obj]->SetCurrentFrame(
                    objects[crossing_obj]->GetCurrentFrame() + 1);
        } else
        {
            if (tics % fordTics == 0 &&
                objects[crossing_obj]->GetCurrentFrame() > 0)
                objects[crossing_obj]->SetCurrentFrame(
                    objects[crossing_obj]->GetCurrentFrame() - 1);
        }
    }
}

// A failed ford uses a slower six-tick interval.
//
// Continue into the water until the last ford frame, play the
// sinking sequence and let the ox drift away.
void RiverCrossClass::MoveFordSink(unsigned long tics)
{
    const int phaseTics = 6;

    if (tics % phaseTics == 0) {
        if (objects[crossing_obj]->GetStatus() == 1)
        {
            objects[crossing_obj]->x -= 2;
            --objects[crossing_obj]->y;
            if (objects[crossing_obj]->GetCurrentFrame() < ford_phases - 1) {
                objects[crossing_obj]->SetCurrentFrame(
                    objects[crossing_obj]->GetCurrentFrame()
                    + 1);
            } else
            {
                objects[crossing_obj]->SetStatus(0);
                objects[sinking_obj]->SetStatus(1);
                objects[sinking_obj]->x = objects[crossing_obj]->x;
                objects[sinking_obj]->y = objects[sinking_obj]->y;  // Self-assignment on the CD.
            }
        } else if (objects[ox_obj]->GetStatus() != 1)
        {
            if (objects[sinking_obj]->GetCurrentFrame() <
                ford_sink_phases - 1) {
                objects[sinking_obj]->SetCurrentFrame(
                    objects[sinking_obj]->GetCurrentFrame()
                    + 1);
            } else {
                // Hide the final sinking frame before releasing the ox.
                if (objects[sinking_obj]->GetStatus() == 1) {
                    objects[sinking_obj]->SetStatus(0);
                    if (Main::soundOn)
                        SinkSound();
                } else if (!objects[ox_obj]->GetStatus()) {
                    objects[ox_obj]->SetStatus(1);
                    objects[ox_obj]->x = objects[sinking_obj]->x;
                    objects[ox_obj]->y = objects[sinking_obj]->y;
                }
            }
        }
    }
}

// Once the ox is adrift, advance the debris in place of the wagon.
// Until then the outcome selects an animation. A stuck wagon uses
// the same crossing as a successful ford.
void RiverCrossClass::MoveWagon(unsigned long tics)
{
    if (objects[ox_obj] && objects[ox_obj]->GetStatus() == 1)
        MoveDebris(tics);
    else if (outcome == fordOK || outcome == fordStuck)
        MoveFordOK(tics);
    else if (outcome == fordSink || outcome == fordTip)
        MoveFordSink(tics);
    else if (outcome == floatOK)
        MoveFloatOK(tics);
    else if (outcome == floatTip)
        MoveFloatTip(tics);
    else if (outcome == ferryOK)
        MoveFerryOK(tics);
    else
        MoveFerryBreak(tics);
}

// RIVER.CPP. Rebuild each affected rectangle from the background
// and the visible objects before drawing it to the window.
// Redraw overlapping sprites in array order so the later ones appear on top.
void RiverCrossClass::RefreshObject(HDC hDC, int obj)
{
    int i;

    if (!objects[obj])
        return;

    objects[obj]->ClearOffscreen(*background, offscreen);

    for (i = 0; i < num_river_objects; i++) {
        if (objects[i])
            if (objects[i]->GetStatus())
                objects[i]->CopyObject(*objects[obj], offscreen, *background);
    }

    objects[obj]->DrawAnimationObject(hDC, *background, offscreen);
}

// The model has already decided whether the wagon makes it across.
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
    LoadString(Main::hSuppInst, landmark->GetName(), text, sizeof text - 1);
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
// is passed by value. SetBits keeps the locked pointer on the sprite.
// Every object starts at frame zero regardless of the animation chosen.
int RiverCrossClass::SetupAniObject(HINSTANCE hInstance, unsigned int resID,
    AnimationObject *aniObj,
    unsigned int *hbits, signed char huge *bits,
    int width, int height,
    int x, int y, int frameCount, int aniID)
{
    if ((*hbits = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)resID,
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


enum { IDS_SINK_SOUND = 20030 };
// Keep the new sound locked while Windows plays it asynchronously.
void RiverCrossClass::SinkSound()
{
    signed char *sndRes;

    sndPlaySound(0, 0);
    if (hSoundRes) {
        GlobalUnlock(hSoundRes);
        FreeResource(hSoundRes);
        hSoundRes = 0;
    }

    hSoundRes = LoadResource(Main::hInstance,
        FindResource(Main::hInstance,
                     MAKEINTRESOURCE(IDS_SINK_SOUND),
                     RT_RCDATA));
    if (Main::cdROMversion)
        CloseMCI();
    if (hSoundRes) {
        sndRes = (signed char *)LockResource(hSoundRes);
        sndPlaySound(sndRes, SND_ASYNC | SND_MEMORY);
    }
}

// The wagon and wreck occupy different slots. RefreshObject skips
// slots that the current outcome did not need to allocate.
// Draw the four pieces of debris last.
void RiverCrossClass::ShowWagon(HDC hDC, unsigned long tics)
{
    RefreshObject(hDC, crossing_obj);
    RefreshObject(hDC, sinking_obj);
    RefreshObject(hDC, ox_obj);
    RefreshObject(hDC, corner_obj);
    RefreshObject(hDC, barrel_obj);
    RefreshObject(hDC, hat_obj);
}

// Stop both the brief sinking effect and the longer crossing sound.
// Only the CD edition opens the latter through MCI.

void RiverCrossClass::Stop()
{
    // Neither sound starts when the player has turned sound off.
    if (Main::soundOn) {
        sndPlaySound(0, 0);
        if (Main::cdROMversion)
            StopMCI();
    }
}
