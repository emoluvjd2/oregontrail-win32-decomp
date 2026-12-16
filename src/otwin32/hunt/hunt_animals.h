#ifndef OTWIN_HUNT_ANIMALS_H
#define OTWIN_HUNT_ANIMALS_H

// Sprite indices and landmark columns use different orders.
// The ten Windows sprite sets include the tumbleweed. The table has a
// chicken column. The table in HUNT_ANIMAL_ORDER converts
// a sprite index to its frequency column before the encounter roll.
// These indices are used when a particular animal needs special handling.
// The two birds occupy the last slots, starting at hunt_first_bird.

#define hunt_rabbit         0
#define hunt_squirrel       1
#define hunt_tumbleweed     2
#define hunt_pronghorn      5
#define hunt_first_bird     8

#endif
