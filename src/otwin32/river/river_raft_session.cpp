#include <windows.h>
#include "../app/random.h"
#include <mmsystem.h>

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/sprite_blitter_runtime.h"

#include "rafting.h"

// Until the progress marker passes 50, pick a course for the last free
// rock slot. Reset the timer even when all slots are busy.
void Rafting::AddRock()
{
    // An unsigned slot of -1 means no rock can be reused yet.
    unsigned int chosen_slot = (unsigned int)-1;
    unsigned int tick = timeGetTime();

    if (little_raft_pos <= 50) {
        if ((unsigned int)(random(1000) + 2000) <=
            tick - rock_time) {
            unsigned int slot;

            rock_time = tick;
            slot = rock1;
            while (1) {
                if (slot >= raft_num_objects) {
                    break;
                }

                if (object[slot]->GetStatus() == 0) {
                    chosen_slot = slot;
                }

                ++slot;
            }

            if (chosen_slot != (unsigned int)-1) {
                short course_index =
                    (short)random(12);
                AnimationObject** sprite =
                    &object[chosen_slot];

                (*sprite)->x = 0;
                (*sprite)->endy = course_index;
                (*sprite)->y = 10;
                (*sprite)->SetStatus(1);
                (*sprite)->SetDirection((short)random(2));
                (*sprite)->InitFrameBits();
            }
        }
    }
}
