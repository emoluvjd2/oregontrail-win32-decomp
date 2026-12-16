#ifndef OTWIN_HUNT_RESOURCES_H
#define OTWIN_HUNT_RESOURCES_H

// Descriptive names for the Win95 resource IDs. The numbers come from
// the EXE and support DLL. Matching Win16 IDs help identify their roles.

// InitHuntDlg loads these button descriptors from the executable.
// Their consecutive IDs are specific to the executable. The same
// numbers in the support DLL refer to different descriptors.
#define HUNT_MOVE_UP        2307
#define HUNT_MOVE_DOWN      2308
#define HUNT_STOP_UP        2309
#define HUNT_STOP_DOWN      2310

// OREGON32.DLL holds the cursor, sprite sheets and sound effects.
// Each of the four selected animals has two sheets. The large one
// occupies an even slot in frame and the small one the following slot.
// Add the animal's sprite index to the base ID to load either size.
#define HUNT_LARGE_SPRITES  2000
#define HUNT_SMALL_SPRITES  2100
#define HUNT_BULLET_IMAGE   2200
#define HUNT_CURSOR         2400

#define HUNT_SHOT_SOUND     2500
#define HUNT_CLICK_SOUND    2501
#define HUNT_HIT_SOUND      2502
#define HUNT_SMALL_HIT      2503
#define HUNT_SPLASH_SOUND   2504

// Each round starts with the smaller of the remaining inventory
// and the dialog's allowance.
#define HUNT_MAX_SHOTS        20

// Time is measured in milliseconds. AddAnimal checks the elapsed
// time before rolling the animal's chance of appearing. A failed
// roll still starts the wait for the next attempt.
#define HUNT_ADD_INTERVAL     300
#define HUNT_SCARE_INTERVAL   20000UL
#define HUNT_TIMER_RESOLUTION 15

// The backdrop starts at (20, 30) in the dialog. The origin of the
// shot animation is measured in pixels within that backdrop.
#define HUNT_BACK_X         20
#define HUNT_BACK_Y         30
#define HUNT_BACK_WIDTH     580
#define HUNT_BACK_HEIGHT    306
#define HUNT_TRANSPARENT    225
#define HUNT_ORIGIN_X       289
#define HUNT_ORIGIN_Y       290

#endif
