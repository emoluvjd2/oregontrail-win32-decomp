#include "river.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// RIVER.CPP, lines 209-232.
// Move the wagon every other tick. Every fourth tick, advance the frame
// as it enters deeper water and reverse the sequence past midstream.
void RiverCrossClass::MoveFordOK(unsigned long tics)
{
    int fordTics = 4;

    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;

        if (objects[crossing_obj]->x +
                objects[crossing_obj]->width >
                (unsigned int)background->width / 2 ||
            objects[crossing_obj]->y +
                objects[crossing_obj]->height >
                (unsigned int)background->height / 2) {
            if (tics % fordTics == 0 &&
                objects[crossing_obj]->current_frame < 3) {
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

#pragma optimize("", on)
