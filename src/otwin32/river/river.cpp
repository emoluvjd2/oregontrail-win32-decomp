// Animate the crossing outcome chosen by the river model.
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "../trail/usergame.h"
#include "../trail/landmark.h"
#include "../app/main.h"
#include "../app/window_rect.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "rivmodel.h"
#include "river.h"
#include "../audio/playback.h"

#define RIVER_SINK_SOUND    20030

// The wagon image depends on both the crossing method and its outcome.
#define kFloat              20010
#define kFloatTip           20011
#define kFerry              20012
#define kFerryBreak         20013
#define kFord               20015
#define kFordSink           20016
#define kOxImage            20018
#define kCornerImage        20019
#define kBarrelImage        20020
#define kHatImage           20021
#define kRiverBackground    20022
#define kNearBank           20023
#define kFarBank            20024

void RiverCrossClass::Animate(HDC hDC, unsigned long tics)
{
    // RIVER.CPP, lines 26-63. The Win32 build retains the snow test but
    // drops the unused color and flag assignments.
    const COLORREF cr_snow = RGB(252, 252, 255);
    const COLORREF cr_green_grass = RGB(58, 250, 0);
    const COLORREF cr_brown_grass = RGB(220, 170, 0);
    COLORREF color;

    if (CUserGame::usergame->GetAccumsnow() > 0) {
        color = cr_snow;
    } else if (CUserGame::usergame->GetAccumrain() > 20) {
        color = cr_green_grass;
    } else {
        color = cr_brown_grass;
    }
    PALETTEENTRY* palEntry = (PALETTEENTRY*)&color;
    palEntry->peFlags = PC_RESERVED;

    objects[right_bank_obj]->x += 2;
    ++objects[right_bank_obj]->y;
    objects[left_bank_obj]->x += 2;
    ++objects[left_bank_obj]->y;

    MoveWagon(tics);

    RefreshObject(hDC, right_bank_obj);
    RefreshObject(hDC, left_bank_obj);
    ShowWagon(hDC, tics);
}

// RIVER.CPP, lines 65-74.
void RiverCrossClass::Display(HDC hDC, unsigned long tics)
{
    ShowWindow(hLandmarkTitle, SW_SHOW);
    background->DrawImage(hDC, river_back_x, river_back_y);
    Animate(hDC, tics);
}

// On alternate ticks, spread debris from the sinking wagon. The hat
// appears one update after the wagon corner and barrel.
void RiverCrossClass::MoveDebris(unsigned long tics)
{
    if ((tics & 1) != 0) {
        return;
    }

    objects[ox_obj]->x -= 2;
    if (objects[corner_obj]->status == 0) {
        objects[corner_obj]->SetStatus(1);
        objects[corner_obj]->x = objects[sinking_obj]->x;
        objects[corner_obj]->y = objects[sinking_obj]->y;
        objects[barrel_obj]->SetStatus(1);
        objects[barrel_obj]->x = objects[sinking_obj]->x;
        objects[barrel_obj]->y = objects[sinking_obj]->y;
        return;
    }

    --objects[corner_obj]->y;
    ++objects[barrel_obj]->y;
    if (objects[hat_obj]->status == 0) {
        objects[hat_obj]->SetStatus(1);
        objects[hat_obj]->x = objects[sinking_obj]->x;
        objects[hat_obj]->y = objects[sinking_obj]->y;
        return;
    }

    ++objects[hat_obj]->x;
}

// On even ticks the ferry moves toward midstream, then switches to the
// breakup animation. Debris starts on a multiple of four ticks after
// the last breakup frame.
void RiverCrossClass::MoveFerryBreak(unsigned long tics)
{
    short sprite_x_value;
    short* sprite_x;
    unsigned short sprite_width;
    unsigned int frame_limit;
    unsigned short frame_value;
    unsigned short* frame;
    short* debris_active;
    AnimationObject* primary_sprite;
    AnimationObject* aftermath_sprite;

    if ((tics & 1) == 0) {
        primary_sprite = objects[crossing_obj];
        if (primary_sprite->status == 1) {
            sprite_width = primary_sprite->width;
            sprite_x = &primary_sprite->x;
            sprite_x_value = *sprite_x;
            // Keep moving diagonally until the center of the ferry has passed
            // both midlines of the background.
            if (((unsigned int)background->width >> 1 <
                    (unsigned int)(sprite_width >> 1) +
                        (int)sprite_x_value) ||
                ((unsigned int)background->height >> 1 <
                    (unsigned int)(primary_sprite->height >> 1) +
                        (int)primary_sprite->y)) {
                *sprite_x = (short)(sprite_x_value - 2);
                --objects[crossing_obj]->y;
                return;
            }
            // Hand off the horizontal position. The breakup sprite already has
            // its own starting height.
            primary_sprite->SetStatus(0);
            objects[sinking_obj]->SetStatus(1);
            objects[sinking_obj]->x = objects[crossing_obj]->x;
            if (Main::soundOn != 0) {
                SinkSound();
                return;
            }
        } else {
            aftermath_sprite = objects[sinking_obj];
            if (aftermath_sprite->status == 1) {
                aftermath_sprite->x =
                    (short)(aftermath_sprite->x - 2);
                --objects[sinking_obj]->y;
                aftermath_sprite = objects[sinking_obj];
                frame_limit = aftermath_sprite->total_frames;
                frame = &aftermath_sprite->current_frame;
                frame_value = *frame;
                --frame_limit;
                if ((int)frame_limit <=
                    (int)frame_value) {
                    aftermath_sprite->SetStatus(0);
                    return;
                }
                ++frame_value;
                *frame = frame_value;
                return;
            }
            // After the last breakup frame disappears, the ox starts the debris
            // sequence where the ferry went under.
            debris_active = &objects[ox_obj]->status;
            if (*debris_active == 0 && (tics & 3) == 0) {
                *debris_active = 1;
                objects[ox_obj]->x = objects[sinking_obj]->x;
                objects[ox_obj]->y = objects[sinking_obj]->y;
            }
        }
    }
}

// RIVER.CPP, lines 152-169. Both crossings advance every other tick.
void RiverCrossClass::MoveFerryOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

void RiverCrossClass::MoveFloatOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

// Move the floating wagon to midstream, then show it sinking for one
// animation step before the ox appears.
void RiverCrossClass::MoveFloatTip(unsigned long tics)
{
    short* sprite_field;
    short sprite_x_value;
    unsigned short sprite_width;
    AnimationObject* primary_sprite;

    if ((tics & 1) == 0) {
        primary_sprite = objects[crossing_obj];
        if (primary_sprite->status == 1) {
            sprite_width = primary_sprite->width;
            sprite_field = &primary_sprite->x;
            sprite_x_value = *sprite_field;
            if (((unsigned int)background->width >> 1 <
                    (unsigned int)(sprite_width >> 1) +
                        (int)sprite_x_value) ||
                ((unsigned int)background->height >> 1 <
                    (unsigned int)(primary_sprite->height >> 1) +
                        (int)primary_sprite->y)) {
                *sprite_field = (short)(sprite_x_value - 2);
                sprite_field = &objects[crossing_obj]->y;
                --*sprite_field;
                return;
            }
            primary_sprite->SetStatus(0);
            objects[sinking_obj]->SetStatus(1);
            objects[sinking_obj]->x = objects[crossing_obj]->x;
            if (Main::soundOn != 0) {
                SinkSound();
                return;
            }
        } else {
            sprite_field = &objects[sinking_obj]->status;
            if (*sprite_field == 1) {
                *sprite_field = 0;
                return;
            }
            sprite_field = &objects[ox_obj]->status;
            if ((*sprite_field == 0) && ((tics & 3) == 0)) {
                *sprite_field = 1;
                objects[ox_obj]->x = objects[sinking_obj]->x;
                objects[ox_obj]->y = objects[sinking_obj]->y;
            }
        }
    }
}

// RIVER.CPP, lines 209-232.
// Move the wagon every other tick. Every fourth tick, advance the frame
// as it enters deeper water and reverse the sequence past midstream.
void RiverCrossClass::MoveFordOK(unsigned long tics)
{
    const int fordTics = 4;

    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;

        if (objects[crossing_obj]->x +
                objects[crossing_obj]->width >
                background->width / 2 ||
            objects[crossing_obj]->y +
                objects[crossing_obj]->height >
                background->height / 2) {
            if (tics % fordTics == 0 &&
                objects[crossing_obj]->current_frame < ford_phases - 1) {
                objects[crossing_obj]->SetCurrentFrame(
                    objects[crossing_obj]->current_frame + 1);
            }
        } else {
            if (tics % fordTics == 0 &&
                objects[crossing_obj]->current_frame > 0) {
                objects[crossing_obj]->SetCurrentFrame(
                    objects[crossing_obj]->current_frame - 1);
            }
        }
    }
}

// Advance the failed ford every sixth tick. The crossing sprite hands
// its horizontal position to the sinking sprite, whose last position
// becomes the starting point for the floating ox.
void RiverCrossClass::MoveFordSink(unsigned long tics)
{
    unsigned short frame_value;
    unsigned short* frame;
    AnimationObject* current_sprite;
    short debris_active;
    short* debris_active_flag;

    const int phaseTics = 6;
    if ((tics % phaseTics) != 0) {
        return;
    }

    current_sprite = objects[crossing_obj];
    if (current_sprite->status == 1) {
        current_sprite->x = (short)(current_sprite->x - 2);
        --objects[crossing_obj]->y;
        current_sprite = objects[crossing_obj];
        frame = &current_sprite->current_frame;
        frame_value = *frame;
        // The fourth crossing frame is the last one. Switch sprites here
        // and leave the first sinking frame for the next animation step.
        if (frame_value >= 3) {
            current_sprite->SetStatus(0);
            objects[sinking_obj]->SetStatus(1);
            objects[sinking_obj]->x = objects[crossing_obj]->x;
            return;
        }
        ++frame_value;
        *frame = frame_value;
        return;
    }

    debris_active_flag = &objects[ox_obj]->status;
    debris_active = *debris_active_flag;
    if (debris_active == 1) {
        return;
    }

    current_sprite = objects[sinking_obj];
    frame = &current_sprite->current_frame;
    frame_value = *frame;
    // Frame two lasts through two phases. First hide the sinking wagon
    // and play the sound. On the next pass start the drifting debris.
    if (frame_value >= 2) {
        if (current_sprite->status == 1) {
            current_sprite->SetStatus(0);
            if (Main::soundOn != 0) {
                SinkSound();
                return;
            }
        } else if (debris_active == 0) {
            *debris_active_flag = 1;
            objects[ox_obj]->x = objects[sinking_obj]->x;
            objects[ox_obj]->y = objects[sinking_obj]->y;
            return;
        }
        return;
    }

    ++frame_value;
    *frame = frame_value;
}

// RIVER.CPP, lines 284-300.
// Choose the animation from the crossing result. Once the ox appears,
// only the debris and the ox keep moving here.
void RiverCrossClass::MoveWagon(unsigned long tics)
{
    if (objects[ox_obj] && objects[ox_obj]->GetStatus() == 1) {
        MoveDebris(tics);
        return;
    }

    if (outcome == fordOK || outcome == fordStuck) {
        MoveFordOK(tics);
        return;
    }

    if (outcome == fordSink || outcome == fordTip) {
        MoveFordSink(tics);
        return;
    }

    if (outcome == floatOK) {
        MoveFloatOK(tics);
        return;
    }

    if (outcome == floatTip) {
        MoveFloatTip(tics);
        return;
    }

    if (outcome == ferryOK) {
        MoveFerryOK(tics);
        return;
    }

    MoveFerryBreak(tics);
}

// RIVER.CPP. Restore the changed rectangle from the background, then
// copy each active sprite in array order before drawing it to the window.
void RiverCrossClass::RefreshObject(HDC hDC, int obj)
{
    int i;

    if (!objects[obj])
        return;

    objects[obj]->ClearOffscreen(background, offscreen);

    for (i = 0; i < num_river_objects; i++) {
        if (objects[i] && objects[i]->GetStatus())
            objects[i]->CopyObject(objects[obj], offscreen, background);
    }

    objects[obj]->DrawAnimationObject(hDC, background, offscreen);
}

// Load the river banks and the wagon for this crossing. The original
// oops flag requests the wreck and debris sprites for a failed crossing.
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
        if (outcome < floatOK) {
            method = ford;
        } else {
            method = caulk;
        }
    } else {
        method = p_method;
    }

    if (outcome == fordSink || outcome == fordTip ||
        outcome == floatTip || outcome == ferryBreak)
        oops = 1;
    else
        oops = 0;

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
        crossRes = MAKEINTRESOURCE(kFord);
    } else if (method == ferry) {
        crossCount = ferry_phases;
        sinkCount = ferry_sink_phases;
        crossRes = MAKEINTRESOURCE(kFerry);
    } else {
        crossCount = float_phases;
        sinkCount = 2;
        crossRes = MAKEINTRESOURCE(kFloat);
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
            sinkRes = MAKEINTRESOURCE(kFordSink);
        } else if (outcome == ferryBreak) {
            sinkCount = ferry_sink_phases;
            sinkRes = MAKEINTRESOURCE(kFerryBreak);
        } else {
            sinkCount = float_sink_phases;
            sinkRes = MAKEINTRESOURCE(kFloatTip);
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
        CLandmark::landmark->GetName(),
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

// Stop the previous sound before replacing its buffer. Keep the new
// resource available while Windows plays it asynchronously.
void RiverCrossClass::SinkSound()
{
    sndPlaySoundA(0, 0);

    void* cached_resource = hSoundRes;
    if (cached_resource != 0) {
        FreeResource(cached_resource);
        hSoundRes = 0;
    }

    HRSRC resource_info = FindResourceA(
        Main::hInstance,
        MAKEINTRESOURCE(RIVER_SINK_SOUND),
        RT_RCDATA);
    hSoundRes =
        LoadResource(Main::hInstance, resource_info);

    if (Main::cdROMversion != 0) {
        CloseMCI();
    }

    cached_resource = hSoundRes;
    if (cached_resource != 0) {
        const char* sound = (const char*)LockResource(cached_resource);
        sndPlaySound(sound, SND_ASYNC | SND_MEMORY);
    }
}

// Refresh the crossing and sinking sprites, then the four debris slots.
// The two riverbanks occupy slots zero and one and stay in place here.
void RiverCrossClass::ShowWagon(void* dc, unsigned long)
{
    RefreshObject(dc, crossing_obj);
    RefreshObject(dc, sinking_obj);
    RefreshObject(dc, ox_obj);
    RefreshObject(dc, corner_obj);
    RefreshObject(dc, barrel_obj);
    RefreshObject(dc, hat_obj);
}

// Stops active sndPlaySound playback and, when the wave-audio backend is
// enabled, stops the current MCI wave device without closing it.
void RiverCrossClass::Stop()
{
    if (Main::soundOn != 0) {
        sndPlaySoundA(0, 0);

        if (Main::cdROMversion != 0) {
            StopMCI();
        }
    }
}
