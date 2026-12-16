// RIVER.CPP. Animate the crossing outcome already chosen by the river model.
#include "river.h"
#include "gamevars.h"
#include "rivmodel.h"
#ifdef OTWIN_GROUPED
#include "river/river_images.h"
#endif
void RiverCrossClass::Animate(HDC hDC, unsigned long tics)
{
    // The grass color occupies the low three bytes of a palette entry.
    tagPALETTEENTRY *palEntry;
    unsigned long color;

    // Snow takes precedence over both grass colors.
    if (Game::usergame->GetAccumsnow() > 0)
    {
        color = cr_snow;
    } else if (Game::usergame->GetAccumrain() > 20)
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
// Borland 5 needs explicit exits in the longer paths below to retain
// the short conditional branches that 3.1 emits for nested tests.
void RiverCrossClass::MoveDebris(unsigned long tics)
{
#if __BORLANDC__ >= 0x500
    if (tics % 2)
        return;
    {
#else
    if (tics % 2 == 0) {
#endif
        objects[ox_obj]->x -= 2;
#if __BORLANDC__ >= 0x500
        if (objects[corner_obj]->GetStatus())
            goto drifting;
        {
#else
        if (!objects[corner_obj]->GetStatus()) {
#endif
            objects[corner_obj]->SetStatus(1);
            objects[corner_obj]->x = objects[sinking_obj]->x;
            objects[corner_obj]->y = objects[sinking_obj]->y;
            objects[barrel_obj]->SetStatus(1);
            objects[barrel_obj]->x = objects[sinking_obj]->x;
            objects[barrel_obj]->y = objects[sinking_obj]->y;
#if __BORLANDC__ >= 0x500
        }
        return;
drifting:
        {
#else
        } else {
#endif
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
#if __BORLANDC__ >= 0x500
    if (tics % 2)
        return;
    {
#else
    if (tics % 2 == 0) {
#endif
#if __BORLANDC__ >= 0x500
        if (objects[crossing_obj]->GetStatus() != 1)
            goto sinking;
#else
        if (objects[crossing_obj]->GetStatus() == 1)
#endif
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
#if __BORLANDC__ >= 0x500
        }
        return;
sinking:
        if (objects[sinking_obj]->GetStatus() != 1)
            goto debris;
#else
        } else if (objects[sinking_obj]->GetStatus() == 1)
#endif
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
#if __BORLANDC__ >= 0x500
        }
        return;
debris:
#else
        } else
#endif
        if (!objects[ox_obj]->GetStatus() && tics % 4 == 0)
        {  // Once the ox appears the next update switches to MoveDebris.
            objects[ox_obj]->SetStatus(1);
            objects[ox_obj]->x = objects[sinking_obj]->x;
            objects[ox_obj]->y = objects[sinking_obj]->y;
        }
    }
}

#include "river/river_motion.inl"

// A floating wagon tips halfway across the picture.
// The tipped image stays visible for one step. On a later
// multiple of four ticks the ox takes its place.
void RiverCrossClass::MoveFloatTip(unsigned long tics)
{
#if __BORLANDC__ >= 0x500
    if (tics % 2)
        return;
    {
#else
    if (tics % 2 == 0) {
#endif
#if __BORLANDC__ >= 0x500
        if (objects[crossing_obj]->GetStatus() != 1)
            goto sinking;
#else
        if (objects[crossing_obj]->GetStatus() == 1)
#endif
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
#if __BORLANDC__ >= 0x500
        }
        return;
sinking:
        if (objects[sinking_obj]->GetStatus() == 1)
#else
        } else if (objects[sinking_obj]->GetStatus() == 1)
#endif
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

#if __BORLANDC__ >= 0x500
    if (tics % 2)
        return;
    {
#else
    if (tics % 2 == 0) {
#endif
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

#if __BORLANDC__ >= 0x500
    if (tics % phaseTics)
        return;
    {
#else
    if (tics % phaseTics == 0) {
#endif
#if __BORLANDC__ >= 0x500
        if (objects[crossing_obj]->GetStatus() != 1)
            goto sinking;
#else
        if (objects[crossing_obj]->GetStatus() == 1)
#endif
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
#if __BORLANDC__ >= 0x500
        }
        return;
sinking:
        if (objects[ox_obj]->GetStatus() == 1)
            return;
#else
        } else if (objects[ox_obj]->GetStatus() != 1)
#endif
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
#if __BORLANDC__ >= 0x500
    // BC5 needs early returns to preserve the separate cleanup after each call.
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
    if (outcome == ferryOK)
#else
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
#endif
        MoveFerryOK(tics);
    else
        MoveFerryBreak(tics);
}
