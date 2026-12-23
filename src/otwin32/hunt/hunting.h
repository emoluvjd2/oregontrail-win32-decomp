#ifndef OTWIN_HUNTING_H
#define OTWIN_HUNTING_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/sprite_blitter_runtime.h"
#include "hunt_outcome.h"

// HUNTING.H. Choose four of the ten sprite sets for each round.
// Each set has a large and a small sheet. Several sprites can share one.
const int max_animals = 4;
const int max_objects = 20;
const unsigned int max_frame_size = 50000U;  // Offscreen buffer in bytes.
const int num_animals = 10;
const int max_moving = 4;

// The first object with zero status terminates each display pass.
struct Hunt {
    int cycle_tic;
    HGLOBAL hoffscreen;
    unsigned char* offscreen;
    int food_shot;
    int bullets_used;
    int shots;
    HGLOBAL hFrame[2 * max_animals];
    void* frame[2 * max_animals];
    HGLOBAL hBullet;
    void* bullet;
    int hunt_animal[max_animals];
    int tumble_dir;
    int bullet_slope;
    int bullet_y_int;
    AnimationTime last_add_time;
    HGLOBAL hgunshot, hgunclick, hhitsnd, hsmhitsnd, hsplash;
    const char *gunshot, *gunclick, *hitsnd, *smhitsnd, *splash;
    int start_animation;
    int animate;
    int hit;
    int hunt_done;
    HDC huntDC;
    DIBObj moveBtnUp;
    DIBObj moveBtnDown;
    DIBObj stopBtnUp;
    DIBObj stopBtnDown;
    AnimationTime scare_timer;
    unsigned int background_frame;
    int hunt_background;
    int bullet_end_x;
    int bullet_end_y;
    HCURSOR arrow;
    HCURSOR gun_sight;
    Image* background;
    AnimationObject* object[max_objects];

    Hunt();
    ~Hunt();

    int CurrentBackground() const
    {
        return background_frame + hunt_background;
    }

    int Background();
    void MoveAnimal(void* dc);
    void AddAnimal();
    int InsertObject(int depth);
    void RemoveObject(int slot);
    void RefreshObjects(void* dc, int slot);

    void MoveBullet(void* dc);
    void FireGun();
    void EraseBullet(void* dc, int slot);
    void CheckHit();

    int CheckAnimalBounds(int slot);
    int CheckWater(int slot);
    int AnimalChance(int animal);
    int HuntMessageLoop(void* dialog);
};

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

// Sprite indices and landmark columns use different orders.
// HUNT_ANIMAL_ORDER maps a sprite to its frequency column. The table
// has a chicken column where the Windows sheets include a tumbleweed.
// These indices are used when a particular animal needs special handling.
// The two birds occupy the last slots, starting at hunt_first_bird.

#define hunt_rabbit         0
#define hunt_squirrel       1
#define hunt_tumbleweed     2
#define hunt_pronghorn      5
#define hunt_first_bird     8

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

// HUNTING.CPP. DWL_USER holds the same Hunt instance used by the animation loop.
void InitHuntDlg(void* hDlg);
void PaintHuntDlg(void* hDlg);

#endif
