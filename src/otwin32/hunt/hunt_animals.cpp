// Set up the hunt and maintain the list of animals in draw order.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "../app/main.h"
#include "../app/random.h"
#include "../trail/usergame.h"
#include "../trail/landmark.h"
#include "../constant.h"
#include "hunting.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "hunt_scene.h"

static inline void* LoadHuntResource(HGLOBAL& handle, LPCSTR name)
{
    HRSRC resource = FindResourceA(Main::hSuppInst, name, RT_RCDATA);
    handle = LoadResource(Main::hSuppInst, resource);
    return LockResource(handle);
}

// Each sprite keeps its own buffers. The hunt shares images and sounds.
Hunt::Hunt()
{
    int animals_picked[max_animals];
    short* freq;
    int animal;
    int rejected;
    int i;

    for (i = 0; i < max_objects; ++i) {
        object[i] = 0;
    }

    background = 0;
    food_shot = 0;
    bullets_used = 0;

    if (CUserGame::usergame->GetBullets() >= HUNT_MAX_SHOTS) {
        shots = HUNT_MAX_SHOTS;
    } else {
        shots = CUserGame::usergame->GetBullets();
    }

    background_frame = 0;
    hunt_background = Background();
    tumble_dir = random(2);
    scare_timer = 0;
    last_add_time = 0;
    gun_sight = LoadCursorA(Main::hSuppInst, MAKEINTRESOURCE(HUNT_CURSOR));
    arrow = LoadCursorA(0, IDC_ARROW);

    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, max_frame_size);
    offscreen = (unsigned char*)GlobalLock(hoffscreen);

    hgunshot = 0;
    gunshot = (const char*)LoadHuntResource(hgunshot, MAKEINTRESOURCE(HUNT_SHOT_SOUND));

    hgunclick = 0;
    gunclick = (const char*)LoadHuntResource(hgunclick, MAKEINTRESOURCE(HUNT_CLICK_SOUND));

    hhitsnd = 0;
    hitsnd = (const char*)LoadHuntResource(hhitsnd, MAKEINTRESOURCE(HUNT_HIT_SOUND));

    hsmhitsnd = 0;
    smhitsnd = (const char*)LoadHuntResource(hsmhitsnd, MAKEINTRESOURCE(HUNT_SMALL_HIT));

    splash = (const char*)LoadHuntResource(hsplash, MAKEINTRESOURCE(HUNT_SPLASH_SOUND));

    hBullet = 0;
    bullet = LoadHuntResource(hBullet, MAKEINTRESOURCE(HUNT_BULLET_IMAGE));

    // Translate sprite IDs to the landmark table for this month.
    freq = CLandmark::landmark->animalfreq[CUserGame::usergame->SimTime.GetMonth()];
    short trans[num_animals] = HUNT_ANIMAL_ORDER;
    for (i = 0; i < max_animals; ++i) {
        animals_picked[i] = no_animal;
    }

    // Choose four different animals available at this location.
    i = 0;
    while (i < max_animals) {
        animal = random(num_animals);
        rejected = 0;
        for (int j = 0; j < max_animals; ++j) {
            if (animals_picked[j] == animal) {
                rejected = 1;
            }
        }

        // The tumbleweed only appears on dry backgrounds.
        unsigned int scene_resource = hunt_background;
        if (scene_resource >= HUNT_POND &&
            ((scene_resource < HUNT_MESAS || scene_resource >= HUNT_RIVER) &&
             scene_resource < HUNT_MEADOW) &&
            animal == hunt_tumbleweed) {
            rejected = 1;
        }

        if (!rejected && freq[trans[animal]] != 0) {
            animals_picked[i++] = animal;
        }
    }

    // Each selected animal owns a pair of sheets in the 2000 and 2100 ranges.
    for (i = 0; i < max_animals; ++i) {
        hFrame[2 * i] = 0;
        animal = animals_picked[i];
        frame[2 * i] = LoadHuntResource(hFrame[2 * i], (LPCSTR)(animal + HUNT_LARGE_SPRITES));

        hFrame[2 * i + 1] = 0;
        frame[2 * i + 1] = LoadHuntResource(hFrame[2 * i + 1], (LPCSTR)(animal + HUNT_SMALL_SPRITES));

        hunt_animal[i] = animal;
    }

    for (i = 0; i < max_objects; ++i) {
        object[i] = new AnimationObject;
    }
}

// Stop playback before releasing the frame and sound resources shared
// by the sprites. The cursor also belongs to this dialog.
Hunt::~Hunt()
{
    sndPlaySoundA(0, 0);

    for (int i = 0; i < max_objects; ++i) {
        delete object[i];
    }

    {
        int remaining_pairs;
        void** resource_pair;
        int (__stdcall *free_resource)(void*);

        resource_pair = hFrame;
        remaining_pairs = 4;
        free_resource = FreeResource;

        do {
            free_resource(resource_pair[0]);
            free_resource(resource_pair[1]);
            resource_pair += 2;
            --remaining_pairs;
        } while (remaining_pairs != 0);

        free_resource(hgunshot);
        free_resource(hgunclick);
        free_resource(hhitsnd);
        free_resource(hsmhitsnd);
        free_resource(hsplash);
        free_resource(hBullet);
    }

    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    DestroyCursor(gun_sight);

    delete background;
}

// Check how common this animal is at the current landmark.
// Each month has eleven probability entries in the route descriptor.
// The special value 5 requires a rain level of at least 400.
int Hunt::AnimalChance(int animal)
{
    int trans[num_animals] = HUNT_ANIMAL_ORDER;
    const short *freq =
        CLandmark::landmark->animalfreq[CUserGame::usergame->SimTime.GetMonth()];
    short test = freq[trans[animal]];
    int base = 10;
    int distance = CUserGame::usergame->TotalMiles - CUserGame::usergame->LastHunt;

    if (distance < 20)
        base = 1;
    else if (distance < 40)
        base = 5;

    if (test != OnlyIfRain)
        return random(100) < test * base;
    if (CUserGame::usergame->GetAccumrain() >= 400) {
        base *= very_common;
        return random(100) < base;
    }
    return 0;
}

/**
 * Select and initialize one of the configured hunt targets when the spawn
 * timer and route-specific probability permit it.
 */
void Hunt::AddAnimal()
{
    int size_index;
    int selected_slot;
    int target_type;
    int y;
    int slot;
    AnimationTime now;

    // These dimensions describe the large and small sheets for each
    // species. The direction of motion is chosen separately below.
    const int large_width[10] = {37, 39, 39, 58, 56, 52, 58, 52, 33, 25};
    const int large_height[num_animals] = {23, 19, 37, 38, 47, 43, 50, 26, 38, 30};
    const int small_width[10] = {32, 36, 39, 52, 50, 48, 54, 44, 28, 22};
    const int small_height[num_animals] = {20, 18, 37, 34, 42, 40, 47, 22, 32, 26};
    const int frame_count[10] = {5, 5, 6, 9, 9, 8, 9, 10, 12, 12};
    const int tick_interval[10] = {75, 90, 90, 200, 150, 85, 175, 125, 90, 80};

    // Pick one of the four loaded pairs first. Use its species ID
    // for the ten-entry tables and its slot to find the artwork.
    selected_slot = random(4);
    target_type = hunt_animal[selected_slot];
    size_index = random(2);

    now = timeGetTime();
    if (now - last_add_time < HUNT_ADD_INTERVAL)
    {
        return;
    }

    // An unsuccessful chance roll also consumes this 300 ms interval.
    last_add_time = now;
    if (!AnimalChance(target_type))
    {
        return;
    }

    // Ground sprites start in one of two vertical bands, at y = 195
    // or 160 plus a random offset. The last two species are birds and
    // start above the horizon, at or above y = 40 or 70.
    if (target_type < hunt_first_bird)
    {
        if (size_index == 0)
        {
            y = random(50 - large_height[target_type]) + 195;
        }
        else
        {
            y = random(47 - small_height[target_type]) + 160;
        }
    }
    else
    {
        if (size_index == 0)
        {
            y = 40 - random(50 - large_height[target_type]);
        }
        else
        {
            y = 70 - random(40 - small_height[target_type]);
        }
    }

    // Sort by the feet, five pixels above the bottom of the image.
    // A full scene has no slot to insert.
    if (size_index == 0)
    {
        slot = InsertObject(large_height[target_type] + y - 5);
    }
    else
    {
        slot = InsertObject(small_height[target_type] + y - 5);
    }

    if (slot == -1)
    {
        return;
    }

    object[slot]->depth =
        (short)(size_index == 0 ? y + large_height[target_type] - 5
                                : y + small_height[target_type] - 5);
    // Start moving. Each pair stores the large sheet first and the
    // small sheet second, independent of the entry edge.
    object[slot]->status = hunt_moving;
    if (size_index == 0)
    {
        object[slot]->bits = (unsigned char*)frame[selected_slot * 2];
        object[slot]->width = (unsigned short)large_width[target_type];
        object[slot]->height = (unsigned short)large_height[target_type];
    }
    else
    {
        object[slot]->bits =
            (unsigned char*)frame[selected_slot * 2 + 1];
        object[slot]->width = (unsigned short)small_width[target_type];
        object[slot]->height = (unsigned short)small_height[target_type];
    }

    object[slot]->total_frames = (unsigned short)frame_count[target_type];
    object[slot]->current_frame = 0;
    // Palette index 225 leaves the underlying scene visible.
    object[slot]->transparent_color = HUNT_TRANSPARENT;
    object[slot]->tic_delta = (unsigned long)tick_interval[target_type];
    object[slot]->id = (unsigned short)target_type;
    object[slot]->y = (short)y;

    // Start 60 pixels beyond either edge of the 580-pixel backdrop.
    // Tumbleweeds share the scene direction instead of drawing a new one.
    if (target_type != hunt_tumbleweed)
    {
        if (random(2) == 0)
        {
            object[slot]->x = -60;
            object[slot]->direction = 0;
        }
        else
        {
            object[slot]->x = 640;
            object[slot]->direction = 1;
        }
    }
    else if (tumble_dir == 0)
    {
        object[slot]->x = -60;
        object[slot]->direction = 0;
    }
    else
    {
        object[slot]->x = 640;
        object[slot]->direction = 1;
    }

    object[slot]->InitFrameBits();
}

// Recycle the last sprite by moving pointers, keeping each image with its
// frame data. A zero depth key can still use the reserved animation slot.
int Hunt::InsertObject(int draw_order_key)
{
    AnimationObject** cursor;
    AnimationObject** scan;
    int active_count;
    int moving_count;

    active_count = 0;
    moving_count = 0;
    cursor = object;
    scan = cursor;

    // The first unused slot ends the active list. A stationary sprite
    // still takes a slot but does not count toward the four moving ones.
    for (;;) {
        short state = (*scan)->status;
        if (state == hunt_unused) {
            break;
        }

        if (state == hunt_moving) {
            ++moving_count;
        }

        ++scan;
        ++active_count;
    }

    // Reserve a slot for the shot and one for the end of the list.
    if ((active_count > max_objects - 3 || moving_count >= max_moving) &&
        draw_order_key != 0) {
        return -1;
    }

    int insert_slot;
    // The two depth ranges use opposite comparisons. Equal keys stop
    // either scan, putting the new sprite ahead of the old one.
    if (draw_order_key >= 150) {
        insert_slot = 0;
        while ((*cursor)->status != hunt_unused &&
               (*cursor)->depth < draw_order_key) {
            ++cursor;
            ++insert_slot;
        }
    } else {
        insert_slot = 0;
        while ((*cursor)->status != hunt_unused &&
               draw_order_key < (*cursor)->depth) {
            ++cursor;
            ++insert_slot;
        }
    }

    int remaining;
    // Keep the last pointer before shifting. Working backward lets each
    // object retain its own frame buffers as the order changes.
    AnimationObject** tail = &object[max_objects - 1];
    AnimationObject* recycled_slot = *tail;
    if (insert_slot < max_objects - 1) {
        remaining = max_objects - 1;
        remaining -= insert_slot;
        do {
            AnimationObject* previous = tail[-1];
            --tail;
            --remaining;
            tail[1] = previous;
        } while (remaining != 0);
    }

    object[insert_slot] = recycled_slot;
    return insert_slot;
}

/**
 * Remove one active sprite from the ordered table, recycle its allocation at
 * the inactive tail, and mark it available for the next spawn.
 */
void Hunt::RemoveObject(int obj)
{
    int i;
    AnimationObject *tempobj;

    tempobj = object[obj];
    for (i = obj; i < max_objects - 1; ++i)
        object[i] = object[i + 1];
    // Keep the inactive sprite available for the next insertion.
    object[i] = tempobj;
    object[i]->SetStatus(hunt_unused);
}
