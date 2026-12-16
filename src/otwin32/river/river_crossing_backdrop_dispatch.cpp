#include "../app/main.h"
// RiverCrossClass movement for each crossing outcome.

#include "river.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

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

#include "river_motion.inl"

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
    AnimationObject* foreground = objects[ox_obj];

    if (foreground != 0 && foreground->status == 1) {
        MoveDebris(tics);
        return;
    }

    enum { fordOK, fordStuck, fordSink, fordTip, floatOK, floatTip, ferryOK, ferryBreak };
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
