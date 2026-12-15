#ifndef OTWIN_HUNT_RUNTIME_STATE_H
#define OTWIN_HUNT_RUNTIME_STATE_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/sprite_blitter_runtime.h"
#include <stddef.h>

#pragma pack(push, 1)
// HUNTING.CPP. The first object with zero status terminates each display pass.
struct Hunt {
    int cycle_tic;
    void* hoffscreen;
    unsigned char* offscreen;
    int food_shot;
    int bullets_used;
    int shots;
    void* hFrame[8];
    void* frame[8];
    void* hBullet;
    void* bullet;
    int hunt_animal[4];
    int tumble_dir;
    int bullet_slope;
    int bullet_y_int;
    AnimationTime last_add_time;
    void *hgunshot, *hgunclick, *hhitsnd, *hsmhitsnd, *hsplash;
    const char *gunshot, *gunclick, *hitsnd, *smhitsnd, *splash;
    int start_animation;
    int animate;
    int hit;
    int hunt_done;
    void* huntDC;
    DIBObj moveBtnUp;
    DIBObj moveBtnDown;
    DIBObj stopBtnUp;
    DIBObj stopBtnDown;
    AnimationTime scare_timer;
    unsigned int background_frame;
    int hunt_background;
    int bullet_end_x;
    int bullet_end_y;
    void* arrow;
    void* gun_sight;
    Image* background;
    AnimationObject* object[20];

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

#pragma pack(pop)

typedef char HuntSize[sizeof(Hunt) == 0x1cc ? 1 : -1];
typedef char HuntFrames[offsetof(Hunt, frame) == 0x38 ? 1 : -1];
typedef char HuntAnimals[offsetof(Hunt, hunt_animal) == 0x60 ? 1 : -1];
typedef char HuntDirection[offsetof(Hunt, tumble_dir) == 0x70 ? 1 : -1];
typedef char HuntTimer[offsetof(Hunt, last_add_time) == 0x7c ? 1 : -1];
typedef char HuntStart[offsetof(Hunt, start_animation) == 0xa8 ? 1 : -1];
typedef char HuntDC[offsetof(Hunt, huntDC) == 0xb8 ? 1 : -1];
typedef char HuntMoveUp[offsetof(Hunt, moveBtnUp) == 0xbc ? 1 : -1];
typedef char HuntMoveDown[offsetof(Hunt, moveBtnDown) == 0xe4 ? 1 : -1];
typedef char HuntStopUp[offsetof(Hunt, stopBtnUp) == 0x10c ? 1 : -1];
typedef char HuntStopDown[offsetof(Hunt, stopBtnDown) == 0x134 ? 1 : -1];
typedef char HuntObjects[offsetof(Hunt, object) == 0x17c ? 1 : -1];

#endif
