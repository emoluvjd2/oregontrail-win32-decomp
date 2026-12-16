#ifndef OTWIN_HUNT_RUNTIME_STATE_H
#define OTWIN_HUNT_RUNTIME_STATE_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/sprite_blitter_runtime.h"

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

    void FireGun();
    int CheckWater(int slot);
    int InsertObject(int depth);
    int Background();
    int AnimalChance(int target_type);
    void AddAnimal();
    void RemoveObject(int slot_index);
    int CheckAnimalBounds(int slot_index);
    void MoveAnimal(void* draw_context);
    void MoveBullet(void* draw_context);
    int HuntMessageLoop(void* dialog);
    void CheckHit();
    void EraseBullet(
        void* draw_context,
        int omitted_slot);
    void RefreshObjects(void* draw_context, int slot);
};

#endif
