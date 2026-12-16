#ifndef OTWIN_HUNT_STATES_H
#define OTWIN_HUNT_STATES_H

// Sprite directions in the movement and shoreline tests.
#define hunt_right          0
#define hunt_left           1

// A zero status ends a pass over the active objects. InsertObject
// counts only moving animals against the limit. Grazing animals and
// those that have finished moving still occupy slots in the display.
#define hunt_unused         0
#define hunt_moving         1
#define hunt_still          2
#define hunt_grazing        4
#define hunt_falling        5
#define hunt_paused         6
#define hunt_bullet         99

#endif
