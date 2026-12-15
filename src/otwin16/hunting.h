#ifndef OTWIN16_HUNTING_H
#define OTWIN16_HUNTING_H

#include "otctrl.h"
#include "animate.h"

// HUNTING.H. The resource and state names below are descriptive.
// The Borland records supply the constants from back_width to max_moving.
//
// InitHuntDlg loads these button descriptors from the executable.
// Their consecutive IDs are specific to the executable. The same
// numbers in the support DLL refer to different descriptors.
#define HUNT_MOVE_UP        2307
#define HUNT_MOVE_DOWN      2308
#define HUNT_STOP_UP        2309
#define HUNT_STOP_DOWN      2310

// OREGONSP.DLL holds the cursor, sprite sheets and sound effects.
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

// Sprite indices and landmark columns use different orders.
// The Windows art contains ten animals. The monthly table also has a
// chicken column. The trans arrays in Hunt and AnimalChance convert
// a sprite index to its frequency column before the encounter roll.
// Only the first three indices and the pronghorn have names below.
// The two birds occupy the last slots, starting at hunt_first_bird.

enum {
    hunt_rabbit = 0,
    hunt_squirrel = 1,
    hunt_tumbleweed = 2,
    hunt_pronghorn = 5,
    hunt_first_bird = 8
};

// A zero status ends a pass over the active objects. InsertObject
// counts only moving animals toward max_moving. Grazing animals and
// those that have finished moving still occupy slots in the display.
enum {
    hunt_unused = 0,
    hunt_moving = 1,
    hunt_still = 2,
    hunt_grazing = 4,
    hunt_falling = 5,
    hunt_paused = 6,
    hunt_bullet = 99
};

// The cursor follows the mouse over the scene and becomes an arrow
// over the dialog controls. WM_NCHITTEST saves the choice for WM_SETCURSOR.
enum {
    kHuntCursor = 0x20,
    kArrowCursor = 0x40
};

// Each round starts with the smaller of the remaining inventory
// and the dialog's allowance.
#define HUNT_MAX_SHOTS        20

// Time is measured in milliseconds. AddAnimal checks the elapsed
// time before rolling the animal's chance of appearing. A failed
// roll still starts the wait for the next attempt.
#define HUNT_ADD_INTERVAL     300
#define HUNT_SCARE_INTERVAL   20000
#define HUNT_TIMER_RESOLUTION 15

// Background selects a group of six raw images in OREGONSP.DLL.
// The Move button cycles through the first three views. With snow
// on the ground the CD edition uses the last three instead.
// The image names describe the artwork in the supplied resources.
#define HUNT_HILLS          19200
#define HUNT_ROCKY_PLAIN    19210
#define HUNT_RED_ROCKS      19220
#define HUNT_POND           19230
#define HUNT_CREEK          19240
#define HUNT_FOOTHILLS      19250
#define HUNT_MESAS          19260
#define HUNT_RIVER          19270
#define HUNT_MEADOW         19280
#define HUNT_PRAIRIE        19290

#define HUNT_SNOW_OFFSET    3

// CheckAnimalBounds and CheckWater use the complete view ID.
// Each normal view shares its shoreline with the corresponding
// snow view. Only the pond, creek, foothills and river groups have
// water tests. In the third pond view the water is out of sight.
#define POND_RIGHT          HUNT_POND
#define POND_WIDE           (HUNT_POND + 1)
#define POND_RIGHT_SNOW     (POND_RIGHT + HUNT_SNOW_OFFSET)
#define POND_WIDE_SNOW      (POND_WIDE + HUNT_SNOW_OFFSET)

// A narrow creek crosses the first view. It runs off the right
// edge of the second and widens in the third.
#define CREEK_LEFT          HUNT_CREEK
#define CREEK_RIGHT         (HUNT_CREEK + 1)
#define CREEK_WIDE          (HUNT_CREEK + 2)
#define CREEK_LEFT_SNOW     (CREEK_LEFT + HUNT_SNOW_OFFSET)
#define CREEK_RIGHT_SNOW    (CREEK_RIGHT + HUNT_SNOW_OFFSET)
#define CREEK_WIDE_SNOW     (CREEK_WIDE + HUNT_SNOW_OFFSET)

// The next three views put the water at the far right, in the
// middle, then along the right edge again.
#define FOOTHILLS_FAR       HUNT_FOOTHILLS
#define FOOTHILLS_CENTER    (HUNT_FOOTHILLS + 1)
#define FOOTHILLS_NEAR      (HUNT_FOOTHILLS + 2)
#define FOOTHILLS_FAR_SNOW  (FOOTHILLS_FAR + HUNT_SNOW_OFFSET)
#define FOOTHILLS_CENTER_SNOW (FOOTHILLS_CENTER + HUNT_SNOW_OFFSET)
#define FOOTHILLS_NEAR_SNOW (FOOTHILLS_NEAR + HUNT_SNOW_OFFSET)

// At dusk the river runs diagonally. Its left and right banks
// depend on the height of the animal's feet within the image.
#define RIVER_BEND          HUNT_RIVER
#define RIVER_RIGHT         (HUNT_RIVER + 1)
#define RIVER_LEFT          (HUNT_RIVER + 2)
#define RIVER_BEND_SNOW     (RIVER_BEND + HUNT_SNOW_OFFSET)
#define RIVER_RIGHT_SNOW    (RIVER_RIGHT + HUNT_SNOW_OFFSET)
#define RIVER_LEFT_SNOW     (RIVER_LEFT + HUNT_SNOW_OFFSET)

// All sixty backgrounds have one byte per pixel. Image draws the
// selected view at the dialog offset. Sprite positions are relative
// to that view. The offscreen buffer holds the affected rectangle
// while the overlapping objects are redrawn.
const int back_width = 580;
const int back_height = 306;
const int back_x = 20;
const int back_y = 30;
const int max_animals = 4;
const int max_objects = 20;
const unsigned int max_frame_size = 50000U;
const unsigned int hunt_trans_color = 225;
const int num_animals = 10;
const int max_moving = 4;

class Hunt {
    friend int far pascal HuntDlgProc(HWND, unsigned int, unsigned int, long);
    friend void InitHuntDlg(HWND hDlg);
    friend void PaintHuntDlg(HWND hDlg);

    unsigned long cycle_tic;
    unsigned int hoffscreen;
    signed char huge *offscreen;

    unsigned int food_shot;
    unsigned int bullets_used;
    unsigned int shots;
    unsigned int hFrame[2 * max_animals];
    signed char huge *frame[2 * max_animals];
    unsigned int hBullet;
    signed char huge *bullet;

    int hunt_animal[max_animals];
    int tumble_dir;
    long bullet_slope;
    int bullet_y_int;
    unsigned long last_add_time;

    unsigned int hgunshot, hgunclick, hhitsnd, hsmhitsnd, hsplash;
    signed char huge *gunshot;
    signed char huge *gunclick;
    signed char huge *hitsnd;
    signed char huge *smhitsnd;
    signed char huge *splash;

    unsigned int Background();

    int start_animation;
    int animate;
    int hit;
    int hunt_done;
    unsigned int huntDC;
    DIBObj moveBtnUp, moveBtnDown;
    DIBObj stopBtnUp, stopBtnDown;
    unsigned long scare_timer;
    unsigned int background_frame;
    unsigned int hunt_background;
    int bullet_end_x;
    int bullet_end_y;
    unsigned int arrow;
    unsigned int gun_sight;
    Image far *background;
    AnimationObject far *object[max_objects];

public:
    Hunt();
    ~Hunt();

    void MoveAnimal(HDC huntDC);
    void AddAnimal();
    int InsertObject(int y);
    void RemoveObject(int obj);
    void RefreshObjects(HDC huntDC, int obj);

    void MoveBullet(HDC huntDC);
    void FireGun();
    void EraseBullet(HDC huntDC, int obj);
    void CheckHit();

    int CheckAnimalBounds(int obj);
    int CheckWater(int obj);
    int AnimalChance(int animal);
    int HuntMessageLoop(HWND hNonModalDlg);

    // The round ends with a count of all food shot. The main window
    // applies the party's carrying limit after the hunt.
#ifdef OTWIN_GROUPED
    unsigned int GetPoundsShot() { return food_shot; }
    unsigned int GetBulletsUsed() { return bullets_used; }
#else
    unsigned int GetPoundsShot(), GetBulletsUsed();
#endif
};
struct HuntResultsInfo {
    // HuntDlgProc supplies these totals and keeps the record alive
    // until SendMessage returns from OTM_HUNT_RESULTS.
    unsigned int bulletsUsed;
    unsigned int poundsShot;

    // The main window limits the load first by party size and then
    // by space in the wagon. Only poundsAccumulated enters the supply.
    unsigned int poundsCarriedBack;
    unsigned int poundsAccumulated;
};

typedef char HuntSize[sizeof(Hunt) == 342 ? 1 : -1];

#endif
