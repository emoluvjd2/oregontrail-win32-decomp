// Run a hunt and return ammunition use and food to the wagon.
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"


#include "usergame.h"
#include "landmark.h"
#include "oregon.h"
#include "otctrl.h"
#include "animate.h"
#include "hunting.h"
// HUNTING.CPP. The CD defines the animation, scene and dialog in this order.
// The current landmark supplies a frequency for each animal this month.

// Select the scene and eligible animals for this hunt. Load both sizes of
// each sprite and limit the available shots to the smaller of 20 and the stock.
Hunt::Hunt()
{
    int i;

    for (i = 0; i < max_objects; ++i)
        object[i] = 0;

    background = 0;
    food_shot = 0;
    bullets_used = 0;
    if (usergame->GetBullets() < HUNT_MAX_SHOTS)
        shots = usergame->GetBullets();
    else
        shots = HUNT_MAX_SHOTS;
    background_frame = 0;
    hunt_background = Background();
    tumble_dir = random(2);
    scare_timer = 0;
    last_add_time = 0;

    gun_sight = LoadCursor(Main::hSuppInst, MAKEINTRESOURCE(HUNT_CURSOR));
    arrow = LoadCursor(0, IDC_ARROW);
    // Reuse this scratch bitmap to restore and redraw the rectangle under each sprite.
    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, max_frame_size);
    offscreen = (signed char huge *)GlobalLock(hoffscreen);

    hgunshot = 0;
    hgunshot = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_SHOT_SOUND),
                     RT_RCDATA));
    gunshot = (signed char huge *)LockResource(hgunshot);
    hgunclick = 0;
    hgunclick = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_CLICK_SOUND),
                     RT_RCDATA));
    gunclick = (signed char huge *)LockResource(hgunclick);
    hhitsnd = 0;
    hhitsnd = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_HIT_SOUND),
                     RT_RCDATA));
    hitsnd = (signed char huge *)LockResource(hhitsnd);
    hsmhitsnd = 0;
    hsmhitsnd = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_SMALL_HIT),
                     RT_RCDATA));
    smhitsnd = (signed char huge *)LockResource(hsmhitsnd);
    hsplash = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_SPLASH_SOUND),
                     RT_RCDATA));
    splash = (signed char huge *)LockResource(hsplash);

    // The projectile image is stored separately from the animal sheets.
    hBullet = 0;
    hBullet = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst,
                     MAKEINTRESOURCE(HUNT_BULLET_IMAGE),
                     RT_RCDATA));
    bullet = (signed char huge *)LockResource(hBullet);

    // The CD calls the flag for an ineligible animal "not".
    int animal;
    int animals_picked[max_animals];
    int not;
    unsigned char *freq = landmark->GetAnimalFreq();
    // Landmark frequencies and the image sheets list the species in different orders.
    int trans[num_animals] = { rabbit, squirrel, tumbleweed, buffalo, deer,
                               pronghorn, elk, bear, goose, mallard };

    // Pick distinct animals available in this scene and month.
    for (i = 0; i < max_animals; ++i)
        animals_picked[i] = no_animal;

    i = 0;
    while (i < max_animals) {
        animal = random(num_animals);
        not = 0;
        for (int j = 0; j < max_animals; ++j)
            if (animals_picked[j] == animal)
                not = 1;
        // Only the open backgrounds in this first branch allow tumbleweeds.
        if (hunt_background < HUNT_POND || (hunt_background >= HUNT_MESAS &&
            hunt_background < HUNT_RIVER) || hunt_background >= HUNT_MEADOW) {
        } else
            if (animal == hunt_tumbleweed)
                not = 1;

        // Keep only species with a nonzero frequency at the current landmark.
        if (!not)
            if (freq[trans[animal]] != 0) {
                animals_picked[i] = animal;
                ++i;
            }
    }
    // Keep a pair of sheets per species, large at the even index and small at the next.
    for (i = 0; i < max_animals; ++i) {
        animal = animals_picked[i];
        hFrame[2 * i] = 0;
        hFrame[2 * i] = LoadResource(Main::hSuppInst,
            FindResource(Main::hSuppInst,
                         (LPCSTR)(animal + HUNT_LARGE_SPRITES),
                         RT_RCDATA));
        frame[2 * i] = (signed char huge *)LockResource(hFrame[2 * i]);
        hFrame[2 * i + 1] = 0;
        hFrame[2 * i + 1] = LoadResource(Main::hSuppInst,
            FindResource(Main::hSuppInst,
                         (LPCSTR)(animal + HUNT_SMALL_SPRITES),
                         RT_RCDATA));
        frame[2 * i + 1] = (signed char huge *)LockResource(hFrame[2 * i + 1]);
        hunt_animal[i] = animal;
    }

    for (i = 0; i < max_objects; ++i)
        object[i] = new AnimationObject;

}

Hunt::~Hunt()
{
    int i;
    // Stop playback before releasing the sound buffers.
    sndPlaySound(0, 0);

    for (i = 0; i < max_objects; ++i)
        delete object[i];
    // Each species has a pair of frame sheets, large first and small second.
    for (i = 0; i < max_animals; ++i) {
        GlobalUnlock(hFrame[2 * i]);
        FreeResource(hFrame[2 * i]);
        GlobalUnlock(hFrame[2 * i + 1]);
        FreeResource(hFrame[2 * i + 1]);
    }
    GlobalUnlock(hgunshot);
    FreeResource(hgunshot);
    GlobalUnlock(hgunclick);
    FreeResource(hgunclick);
    GlobalUnlock(hhitsnd);
    FreeResource(hhitsnd);
    GlobalUnlock(hsmhitsnd);
    FreeResource(hsmhitsnd);
    GlobalUnlock(hsplash);
    FreeResource(hsplash);

    GlobalUnlock(hBullet);
    FreeResource(hBullet);
    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    DestroyCursor(gun_sight);
    delete background;
}

// HUNTING.CPP, lines 175-209. Convert animation indices to landmark frequencies.
int Hunt::AnimalChance(int animal)
{
    unsigned char *freq = landmark->GetAnimalFreq();

    // Translate the sprite ID to the corresponding landmark column.
    int trans[num_animals] = { rabbit, squirrel, tumbleweed, buffalo, deer,
                               pronghorn, elk, bear, goose, mallard };

    // Hunting again within forty miles reduces the chance of an encounter.
    unsigned char test = freq[trans[animal]];
    int base = 10;

    if (usergame->GetTotalMiles() - usergame->GetLastHunt() < 20) {
        base = 1;
    } else if (usergame->GetTotalMiles() - usergame->GetLastHunt() < 40)
        base = 5;

    // Some landmarks list a species only when the ground is wet.
    if (test == OnlyIfRain) {
        if (usergame->GetAccumrain() >= 400) {
            if (random(100) < base * very_common) {
                return 1;
            } else
                return 0;
        }
        // Below the rain threshold, fall through to the final return.
    } else {
        if (random(100) < base * test)
            return 1;
        else
            return 0;
    }

    return 0;
}

// Select the sprite size, entry side and drawing depth for a new animal.
void Hunt::AddAnimal()
{
    // w and h are the large size, w2 and h2 the small. f counts frames and t is the delay.
    int w[] = { 37, 39, 39, 58, 56, 52, 58, 52, 33, 25 };
    int h[] = { 23, 19, 37, 38, 47, 43, 50, 26, 38, 30 };
    int w2[] = { 32, 36, 39, 52, 50, 48, 54, 44, 28, 22 };
    int h2[] = { 20, 18, 37, 34, 42, 40, 47, 22, 32, 26 };
    int f[] = { 5, 5, 6, 9, 9, 8, 9, 10, 12, 12 };
    int t[] = { 75, 90, 90, 200, 150, 85, 175, 125, 90, 80 };

    int picked = random(max_animals);
    int animal = hunt_animal[picked];
    int y_pos;
    int size = random(2);

    unsigned long timer = timeGetTime();
    if (timer - last_add_time < HUNT_ADD_INTERVAL)
        return;

    last_add_time = timer;

    if (!AnimalChance(animal))
        return;

    if (animal < hunt_first_bird) {
        if (!size)
            y_pos = random(50 - h[animal]) + 195;
        else
            y_pos = random(47 - h2[animal]) + 160;
        // Birds appear above the horizon.
    } else {
        if (!size)
            y_pos = 40 - random(50 - h[animal]);
        else
            y_pos = 70 - random(40 - h2[animal]);
    }

    // Insert at the depth of the feet, five pixels above the bottom edge.
    int i;

    if (!size)
        i = InsertObject(y_pos + h[animal] - 5);
    else
        i = InsertObject(y_pos + h2[animal] - 5);

    // InsertObject returns -1 when the scene is full.
    if (i != -1) {
        if (!size)
            object[i]->SetDepth(y_pos + h[animal] - 5);
        else
            object[i]->SetDepth(y_pos + h2[animal] - 5);

        object[i]->SetStatus(hunt_moving);
        if (!size) {
            object[i]->SetBits(frame[2 * picked]);
            object[i]->width = w[animal];
            object[i]->height = h[animal];
        } else {
            object[i]->SetBits(frame[2 * picked + 1]);
            object[i]->width = w2[animal];
            object[i]->height = h2[animal];
        }
        object[i]->SetTotalFrames(f[animal]);
        object[i]->SetCurrentFrame(0);
        object[i]->SetTransparentColor(hunt_trans_color);
        object[i]->SetTicDelta(t[animal]);
        object[i]->SetId(animal);
        object[i]->y = y_pos;
        if (animal != hunt_tumbleweed) {
            if (!random(2)) {
                object[i]->x = -60;
                object[i]->SetDirection(0);
            } else {
                object[i]->x = 640;
                object[i]->SetDirection(1);
            }
        } else
            if (!tumble_dir) {
                object[i]->x = -60;
                object[i]->SetDirection(0);
            } else {
                object[i]->x = 640;
                object[i]->SetDirection(1);
            }

        object[i]->InitFrameBits();
    }
}

int Hunt::InsertObject(int y)
{
    int i, j = 0;

    for (i = 0; object[i]->GetStatus(); ++i)
        if (object[i]->GetStatus() == hunt_moving) ++j;

    if ((i > max_objects - 3 || j >= max_moving) && y != 0)
        return -1;

    if (y >= 150) {
        for (i = 0; object[i]->GetStatus() && object[i]->GetDepth() < y; )
            ++i;
    } else {
        for (i = 0; object[i]->GetStatus() && object[i]->GetDepth() > y; )
            ++i;
    }
    // The last slot supplies a reusable sprite.
    AnimationObject *tempobj;
    tempobj = object[max_objects - 1];
    for (j = max_objects - 1; j > i; --j)
        object[j] = object[j - 1];

    object[i] = tempobj;
    return i;
}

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

// HUNTING.CPP, lines 350-432.
// The landmark identifies the next stop on the trail. Between stops,
// the scene can vary from one visit to another.

// The floppy release uses one of two backgrounds. On CD the resource ID
// identifies a group of six frames. The dialog cycles through three
// positions, while accumulated snow selects the second set of three.

// Rain affects the first region, through the Big Blue River.
unsigned int Hunt::Background()
{
    unsigned int base = HUNT_HILLS;

    int landmark = usergame->GetNextLandmark();
    int accumulated_rain = usergame->GetAccumrain();
    int accumulated_snow = usergame->GetAccumsnow();

    if (!Main::cdROMversion) {
        if (landmark <= fort_laramie)
            base = HUNT_HILLS;
        else
            base = HUNT_PRAIRIE;
    } else {
        if (landmark <= big_blue_river) {
            if (accumulated_rain <= 400) {
                if (!random(2)) {
                    base = HUNT_ROCKY_PLAIN;
                } else
                    base = HUNT_PRAIRIE;

            } else {
                if (!random(2)) {
                    base = HUNT_POND;
                } else
                    base = HUNT_HILLS;
            }
        }
        // After the Big Blue the trail always uses the river through Chimney Rock.
        if (landmark > big_blue_river && landmark <= chimney_rock)
            base = HUNT_RIVER;

        if (landmark == fort_laramie) {
            if (!random(2)) {
                base = HUNT_RED_ROCKS;
            } else
                base = HUNT_RIVER;
        }
        // Two coin flips give the creek half the visits, the rocks and mesas a quarter each.
        if (landmark > fort_laramie && landmark <= green_river) {
            if (!random(2)) {
                base = HUNT_CREEK;
            } else {
                if (!random(2)) {
                    base = HUNT_RED_ROCKS;
                } else
                    base = HUNT_MESAS;
            }
        }

        if (landmark > green_river && landmark <= fort_boise) {
            if (!random(2)) {
                base = HUNT_CREEK;
            } else
                base = HUNT_FOOTHILLS;
        }

        if (landmark > fort_boise) {
            int i = random(4);
            switch (i) {
            case 0:
                base = HUNT_CREEK;
                break;
            case 1:
                base = HUNT_FOOTHILLS;
                break;
            case 2:
                base = HUNT_RIVER;
                break;
            case 3:
                base = HUNT_MEADOW;
                break;
            default:
                base = HUNT_MEADOW;
                break;
            }
        }
        // Move cycles within the current three views. Snow shifts the whole set together.
        if (accumulated_snow > 0)
            base += HUNT_SNOW_OFFSET;
    }
    return base;
}

int Hunt::CheckAnimalBounds(int obj)
{
    // cb selects the bitmap. Test the animal's leading edge at foot level.
    int cb = hunt_background + background_frame;
    int dir = object[obj]->GetDirection();
    int x = object[obj]->x;
    int y = object[obj]->y + object[obj]->height;
    // Direction 0 moves right, so its leading edge is x + width. Direction 1 uses x.
    // Birds and open ground need only the outside edges of the scene.
    if (cb < HUNT_POND || (cb >= HUNT_MESAS && cb < HUNT_RIVER) || cb >= HUNT_MEADOW ||
        object[obj]->GetId() >= hunt_first_bird)
        goto check_outer_boundary;
    if (cb == POND_RIGHT || cb == POND_RIGHT_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 340)
            object[obj]->SetDirection(1);
    }
    // Where the pond fills the right edge, discard animals entering from that side.
    if (cb == POND_WIDE || cb == POND_WIDE_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 165)
            object[obj]->SetDirection(1);
    }
    // With two banks visible, reverse an animal as soon as it steps into the creek.
    if (cb == CREEK_LEFT || cb == CREEK_LEFT_SNOW) {
        if (dir == 1 && x < 205 && x > 75)
            object[obj]->SetDirection(0);

        if (dir == 0 && x + object[obj]->width > 75 && x + object[obj]->width < 205)
            object[obj]->SetDirection(1);
    }

    if (cb == CREEK_RIGHT || cb == CREEK_RIGHT_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 450)
            object[obj]->SetDirection(1);
    }

    if (cb == CREEK_WIDE || cb == CREEK_WIDE_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 310)
            object[obj]->SetDirection(1);
    }
    // The foothill views put water at the right, between two banks, then at the right again.
    if (cb == FOOTHILLS_FAR || cb == FOOTHILLS_FAR_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 500)
            object[obj]->SetDirection(1);
    }

    if (cb == FOOTHILLS_CENTER || cb == FOOTHILLS_CENTER_SNOW) {
        if (dir == 1 && x < 205 && x > 75)
            object[obj]->SetDirection(0);

        if (dir == 0 && x + object[obj]->width > 75 && x + object[obj]->width < 205)
            object[obj]->SetDirection(1);
    }

    if (cb == FOOTHILLS_NEAR || cb == FOOTHILLS_NEAR_SNOW) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 450)
            object[obj]->SetDirection(1);
    }
    // Each height band has its own pair of riverbanks. Larger y is closer to the viewer.
    if (cb == RIVER_BEND || cb == RIVER_BEND_SNOW) {
        if (y > 240) {
            if (dir == 1 && x < 560 && x > 270)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 270 && x + object[obj]->width < 560)
                object[obj]->SetDirection(1);

        } else if (y > 220) {
            if (dir == 1 && x < 500 && x > 240)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 240 && x + object[obj]->width < 500)
                object[obj]->SetDirection(1);

        } else if (y > 200) {
            if (dir == 1 && x < 430 && x > 210)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 210 && x + object[obj]->width < 430)
                object[obj]->SetDirection(1);

        } else if (y > 180) {
            if (dir == 1 && x < 350 && x > 200)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 200 && x + object[obj]->width < 350)
                object[obj]->SetDirection(1);

        } else if (y > 160) {
            if (dir == 1 && x < 300 && x > 180)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 180 && x + object[obj]->width < 300)
                object[obj]->SetDirection(1);
        }
    }
    // The far bank leaves the picture below y = 200. No animals can enter there.
    if (cb == RIVER_RIGHT || cb == RIVER_RIGHT_SNOW) {
        if (y > 240) {
            if (dir == 1 && x > 580) {
                RemoveObject(obj);
                return 0;
            }
            if (dir == 0 && x + object[obj]->width > 460)
                object[obj]->SetDirection(1);

        } else if (y > 220) {
            if (dir == 1 && x > 580) {
                RemoveObject(obj);
                return 0;
            }
            if (dir == 0 && x + object[obj]->width > 430)
                object[obj]->SetDirection(1);

        } else if (y > 200) {
            if (dir == 1 && x > 580) {
                RemoveObject(obj);
                return 0;
            }
            if (dir == 0 && x + object[obj]->width > 400)
                object[obj]->SetDirection(1);

        } else if (y > 180) {
            if (dir == 1 && x < 540 && x > 390)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 390 && x + object[obj]->width < 540)
                object[obj]->SetDirection(1);

        } else if (y > 160) {
            if (dir == 1 && x < 490 && x > 370)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 370 && x + object[obj]->width < 490)
                object[obj]->SetDirection(1);
        }
    }
    // In the left view both banks are visible in every band.
    if (cb == RIVER_LEFT || cb == RIVER_LEFT_SNOW) {
        if (y > 240) {
            if (dir == 1 && x < 410 && x > 120)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 120 && x + object[obj]->width < 410)
                object[obj]->SetDirection(1);

        } else if (y > 220) {
            if (dir == 1 && x < 350 && x > 90)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 90 && x + object[obj]->width < 350)
                object[obj]->SetDirection(1);

        } else if (y > 200) {
            if (dir == 1 && x < 280 && x > 60)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 60 && x + object[obj]->width < 280)
                object[obj]->SetDirection(1);

        } else if (y > 180) {
            if (dir == 1 && x < 200 && x > 50)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 50 && x + object[obj]->width < 200)
                object[obj]->SetDirection(1);

        } else if (y > 160) {
            if (dir == 1 && x < 150 && x > 30)
                object[obj]->SetDirection(0);

            if (dir == 0 && x + object[obj]->width > 30 && x + object[obj]->width < 150)
                object[obj]->SetDirection(1);
        }
    }

    // The large margin lets a sprite move completely off the bitmap.
check_outer_boundary:
    // Read the direction again in case the shoreline just turned the animal around.
    if ((object[obj]->GetDirection() == 1 && object[obj]->x < -80) ||
        (object[obj]->GetDirection() == 0 && object[obj]->x > 660)) {
        RemoveObject(obj);
        return 0;
    } else {
        return 1;
    }

}

int Hunt::CheckWater(int obj)
{
    // A falling bird lands at the lower right of its sprite, in pixels from the image origin.
    int cb = hunt_background + background_frame;
    int dir = object[obj]->GetDirection();  // Recorded local, unused here.
    int x = object[obj]->x;
    int y = object[obj]->y + object[obj]->height;
    // cb is the displayed bitmap ID. The group already includes the snow offset.
    // Only pond, creek, foothills and river views can produce a splash.
    if (cb < HUNT_POND || (cb >= HUNT_MESAS && cb < HUNT_RIVER) || cb >= HUNT_MEADOW) {
        return 0;
    } else {
        if (cb == POND_RIGHT || cb == POND_RIGHT_SNOW) {
            if (x + object[obj]->width > 340)
                return 1;
        }

        if (cb == POND_WIDE || cb == POND_WIDE_SNOW) {
            if (x + object[obj]->width > 165)
                return 1;
        }
        // At the narrow creek both banks are visible. The bank pixels themselves are dry.
        if (cb == CREEK_LEFT || cb == CREEK_LEFT_SNOW) {
            if (x + object[obj]->width > 75 && x + object[obj]->width < 205)
                return 1;
        }

        if (cb == CREEK_RIGHT || cb == CREEK_RIGHT_SNOW) {
            if (x + object[obj]->width > 450)
                return 1;
        }

        if (cb == CREEK_WIDE || cb == CREEK_WIDE_SNOW) {
            if (x + object[obj]->width > 310)
                return 1;
        }
        // The foothill views reuse two of the creek outlines, in a different order.
        if (cb == FOOTHILLS_FAR || cb == FOOTHILLS_FAR_SNOW) {
            if (x + object[obj]->width > 500)
                return 1;
        }

        if (cb == FOOTHILLS_CENTER || cb == FOOTHILLS_CENTER_SNOW) {
            if (x + object[obj]->width > 75 && x + object[obj]->width < 205)
                return 1;
        }

        if (cb == FOOTHILLS_NEAR || cb == FOOTHILLS_NEAR_SNOW) {
            if (x + object[obj]->width > 450)
                return 1;
        }
        // The river bends across the picture. Pick a horizontal slice by the bird's feet.
        if (cb == RIVER_BEND || cb == RIVER_BEND_SNOW) {
            if (y > 240) {
                if (x + object[obj]->width > 270 && x + object[obj]->width < 560)
                    return 1;

            } else if (y > 220) {
                if (x + object[obj]->width > 240 && x + object[obj]->width < 500)
                    return 1;

            } else if (y > 200) {
                if (x + object[obj]->width > 210 && x + object[obj]->width < 430)
                    return 1;

            } else if (y > 180) {
                if (x + object[obj]->width > 200 && x + object[obj]->width < 350)
                    return 1;

            } else if (y > 160) {
                if (x + object[obj]->width > 180 && x + object[obj]->width < 300)
                    return 1;
            }
        }
        // In the foreground of this view the far bank runs off the right edge.
        if (cb == RIVER_RIGHT || cb == RIVER_RIGHT_SNOW) {
            if (y > 240) {
                if (x + object[obj]->width > 460)
                    return 1;

            } else if (y > 220) {
                if (x + object[obj]->width > 430)
                    return 1;

            } else if (y > 200) {
                if (x + object[obj]->width > 400)
                    return 1;

            } else if (y > 180) {
                if (x + object[obj]->width > 390 && x + object[obj]->width < 540)
                    return 1;

            } else if (y > 160) {
                if (x + object[obj]->width > 370 && x + object[obj]->width < 490)
                    return 1;
            }
        }
        // Both banks stay visible in the left view. Each band widens toward the viewer.
        if (cb == RIVER_LEFT || cb == RIVER_LEFT_SNOW) {
            if (y > 240) {
                if (x + object[obj]->width > 120 && x + object[obj]->width < 410)
                    return 1;

            } else if (y > 220) {
                if (x + object[obj]->width > 90 && x + object[obj]->width < 350)
                    return 1;

            } else if (y > 200) {
                if (x + object[obj]->width > 60 && x + object[obj]->width < 280)
                    return 1;

            } else if (y > 180) {
                if (x + object[obj]->width > 50 && x + object[obj]->width < 200)
                    return 1;

            } else if (y > 160) {
                if (x + object[obj]->width > 30 && x + object[obj]->width < 150)
                    return 1;
            }
        }
    }

    // Keep the bird on the ground. MoveAnimal removes it only after a splash.
    return 0;
}

void Hunt::MoveAnimal(HDC huntDC)
{
    unsigned long tic;
    int i;
    // Each row is indexed by species. Step is in pixels, agility is a percent per move.
    // mf counts movement frames. ldf marks the end of the falling sequence.
    int step[] = { 15, 15, 20, 5, 15, 20, 15, 5, 15, 20 };
    int mf[] = { 3, 3, 6, 4, 3, 3, 3, 8, 10, 10 };
    int agility[] = { 6, 6, 0, 1, 3, 4, 2, 2, 0, 0 };
    int graze[] = { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0 };
    int ldf[] = { 5, 5, 0, 6, 5, 5, 5, 10, 12, 12 };
    // Active sprites occupy the front of the list. The first unused slot ends the scan.
    for (i = 0; object[i]->GetStatus(); ++i) {
        if (scare_timer)
            if (timeGetTime() - scare_timer > HUNT_SCARE_INTERVAL)
                scare_timer = 0;

        // These four states have timed frames. A change can take effect
        // again on this pass because the state tests below are independent.
        if (object[i]->GetStatus() == hunt_moving ||
            object[i]->GetStatus() == hunt_paused ||
            object[i]->GetStatus() == hunt_grazing ||
            object[i]->GetStatus() == hunt_falling) {

            unsigned long timer = timeGetTime();
            tic = object[i]->GetLastTimeDrawn();
            if (object[i]->GetTicDelta() < timer - tic) {
                // Each sprite has its own delay between successive frames.
                object[i]->SetLastTimeDrawn(timer);
                if (object[i]->GetStatus() == hunt_falling) {
                    if (object[i]->GetId() < hunt_first_bird) {
                        int nf;
                        nf = object[i]->GetCurrentFrame();
                        ++nf;
                        if (ldf[object[i]->GetId()] <= nf) {
                            object[i]->SetStatus(hunt_still);
                        } else {
                            object[i]->SetCurrentFrame(nf);
                            if (object[i]->GetDirection() == 1) {
                                object[i]->x -= step[object[i]->GetId()];
                            } else
                                object[i]->x += step[object[i]->GetId()];

                            if (CheckAnimalBounds(i) == 1)
                                RefreshObjects(huntDC, i);
                        }
                    } else {
                        object[i]->y += 45 - step[object[i]->GetId()];
                        if (object[i]->GetDirection() == 1) {
                            object[i]->x -= 10;
                        } else
                            object[i]->x += 10;
                        // At landing height, the shoreline decides whether the bird stays or sinks.
                        if (object[i]->y >= object[i]->endy) {
                            object[i]->SetStatus(hunt_still);
                            object[i]->SetCurrentFrame(object[i]->GetTotalFrames() - 1);
                            if (!CheckWater(i)) {
                                if (Main::soundOn) {
                                    sndPlaySound(NULL, 0);
                                    sndPlaySound((LPCSTR)smhitsnd, SND_ASYNC | SND_MEMORY);
                                }
                            } else {
                                if (Main::soundOn) {
                                    sndPlaySound(NULL, 0);
                                    sndPlaySound((LPCSTR)splash, SND_ASYNC | SND_MEMORY);
                                }
                                // Restore the water and the other sprites before removing this one.
                                object[i]->ClearOffscreen(*background, offscreen);
                                for (int j = 0; object[j]->GetStatus(); ++j)
                                    if (j != i)
                                        object[j]->CopyObject(*object[i], offscreen, *background);

                                object[i]->DrawAnimationObject(huntDC, *background, offscreen);
                                RemoveObject(i);
                            }
                        }
                        if (CheckAnimalBounds(i) == 1)
                            RefreshObjects(huntDC, i);
                    }
                }
                if (object[i]->GetStatus() == hunt_paused) {
                    if (random(100) < 1) {
                        object[i]->SetStatus(hunt_moving);
                        object[i]->SetCurrentFrame(0);
                        object[i]->SetDirection(random(2));
                    } else
                        if (random(100) < 10) {
                            object[i]->SetStatus(hunt_grazing);
                            object[i]->SetCurrentFrame(object[i]->GetTotalFrames() - 3 + random(2));
                            RefreshObjects(huntDC, i);
                        }
                }
                // The two grazing frames precede the final standing pose in each grazing sheet.
                if (object[i]->GetStatus() == hunt_grazing) {
                    if (random(100) < 1) {
                        object[i]->SetStatus(hunt_moving);
                        object[i]->SetCurrentFrame(0);
                        object[i]->SetDirection(random(2));
                    } else
                        if (random(100) < 1) {
                            object[i]->SetStatus(hunt_paused);
                            object[i]->SetCurrentFrame(object[i]->GetTotalFrames() - 1);
                            RefreshObjects(huntDC, i);
                        } else
                            if (random(100) < 5) {
                                object[i]->SetCurrentFrame(object[i]->GetTotalFrames() - 3 + random(2));
                                RefreshObjects(huntDC, i);
                            }
                }

                // A scare suppresses the transition to a grazing pause.
                if (object[i]->GetStatus() == hunt_moving) {
                    if (graze[object[i]->GetId()] && random(100) < 5 && !scare_timer) {
                        object[i]->SetStatus(hunt_paused);
                        object[i]->SetCurrentFrame(object[i]->GetTotalFrames() - 1);
                        RefreshObjects(huntDC, i);
                    }
                }
                if (object[i]->GetStatus() == hunt_moving) {
                    if (agility[object[i]->GetId()] &&
                        random(100) < agility[object[i]->GetId()]) {
                        if (!object[i]->GetDirection())
                            object[i]->SetDirection(1);
                        else
                            object[i]->SetDirection(0);
                    }

                    // A startled animal travels three extra pixels per tick.
                    int scare = 0;
                    if (scare_timer > 0)
                        scare = 3;

                    if (object[i]->GetDirection() == 1) {
                        object[i]->x -= step[object[i]->GetId()] + scare;
                    } else
                        object[i]->x += step[object[i]->GetId()] + scare;

                    // Advance the frame only if the sprite is still active.
                    if (CheckAnimalBounds(i) == 1) {
                        unsigned int next_frame = object[i]->GetCurrentFrame();
                        ++next_frame;
                        object[i]->SetCurrentFrame(next_frame);
                        if (object[i]->GetCurrentFrame() >= mf[object[i]->GetId()])
                            object[i]->SetCurrentFrame(0);
                    }
                    RefreshObjects(huntDC, i);
                }
            }
        }
        MoveBullet(huntDC);
    }
}

// Rebuild the affected rectangle in object order, including obj itself.
void Hunt::RefreshObjects(HDC huntDC, int obj)
{
    int j;

    object[obj]->ClearOffscreen(*background, offscreen);

    for (j = 0; object[j]->GetStatus(); j++)
        object[j]->CopyObject(*object[obj], offscreen, *background);

    // Copy the completed rectangle to the dialog in one pass.
    object[obj]->DrawAnimationObject(huntDC, *background, offscreen);

}

// Rebuild the same rectangle without the object that just disappeared.
void Hunt::EraseBullet(HDC huntDC, int obj)
{
    object[obj]->ClearOffscreen(*background, offscreen);

    for (int j = 0; object[j]->GetStatus(); j++)
        if (j != obj)
            object[j]->CopyObject(*object[obj], offscreen, *background);

    // Draw the restored background and any overlapping sprites.
    object[obj]->DrawAnimationObject(huntDC, *background, offscreen);

}

void Hunt::MoveBullet(HDC huntDC)
{
    int i, obj = -1;
    int x, y;

    for (i = 0; i < max_objects - 1 && object[i]->GetStatus(); ++i) {
        if (object[i]->GetStatus() == hunt_bullet)
            obj = i;
    }

    // An inactive slot terminates the list even when spare slots remain.
    if (obj == -1)
        return;

    // Movement is timed independently of the pass over the active list.

    unsigned long timer = timeGetTime();
    unsigned long tic = object[obj]->GetLastTimeDrawn();
    if (object[obj]->GetTicDelta() > timer - tic)
        return;

    object[obj]->SetLastTimeDrawn(timer);

    x = object[obj]->x;
    y = object[obj]->y;

    switch (object[obj]->GetDirection()) {
    case 0:
        y -= 8;
        if (bullet_end_y > y) {
            EraseBullet(huntDC, obj);
            CheckHit();
            RemoveObject(obj);
            return;
        }
        break;
    case 1:
        x -= 8;
        y = bullet_slope * x / 1000 + bullet_y_int;
        if (bullet_end_x > x) {
            EraseBullet(huntDC, obj);
            CheckHit();
            RemoveObject(obj);
            return;
        }
        break;
    case 2:
    case 3:
        y -= 8;
        x = ((long)y - bullet_y_int) * 1000 / bullet_slope;
        if (bullet_end_y > y) {
            EraseBullet(huntDC, obj);
            CheckHit();
            RemoveObject(obj);
            return;
        }
        break;
    case 4:
        x += 8;
        y = bullet_slope * x / 1000 + bullet_y_int;
        if (bullet_end_x < x) {
            EraseBullet(huntDC, obj);
            CheckHit();
            RemoveObject(obj);
            return;
        }
        break;
    default:
        EraseBullet(huntDC, obj);
        RemoveObject(obj);
        return;
    }

    object[obj]->x = x;
    object[obj]->y = y;

    RefreshObjects(huntDC, obj);
}

void Hunt::FireGun()
{
    int i, dx, dy, q;

    bullet_end_x -= 20;
    bullet_end_y -= 30;

    // The mouse position is now relative to the background image.
    if (bullet_end_x <= 0 || bullet_end_x + 5 > 579 ||
        bullet_end_y <= 0 || bullet_end_y + 5 >= 290)
        return;

    if (!shots) {

        if (Main::soundOn) {
            sndPlaySound(NULL, 0);
            sndPlaySound((LPCSTR)gunclick, SND_ASYNC | SND_MEMORY);
        }
        return;
    }

    for (i = 0; i < max_objects - 1 && object[i]->GetStatus(); ++i)
        if (object[i]->GetStatus() == hunt_bullet)
            return;

    i = InsertObject(0);
    if (i != -1) {
        object[i]->SetDepth(0);
        object[i]->SetStatus(hunt_bullet);
        object[i]->SetBits(bullet);
        object[i]->width = 5;
        object[i]->height = 5;
        object[i]->SetTotalFrames(1);
        object[i]->SetCurrentFrame(0);
        object[i]->SetTransparentColor(hunt_trans_color);
        object[i]->SetTicDelta(11);
        object[i]->SetId(99);
        object[i]->y = 290;
        object[i]->x = 289;

        dx = bullet_end_x - 289;
        dy = bullet_end_y - 290;

        if (dx > -3 && dx < 3) {
            q = 0;
        } else if (dx > 0) {
            if (dx > -dy)
                q = 4;
            else
                q = 3;
        } else {
            if (-dx > -dy)
                q = 1;
            else
                q = 2;
        }

        object[i]->SetDirection(q);
        if (q) {
            bullet_slope = (long)dy * 1000 / dx;
            bullet_y_int = -(bullet_slope * bullet_end_x / 1000 - bullet_end_y);
        }
        object[i]->InitFrameBits();
        // Startle stationary animals and turn them away from the center.
        for (i = 0; i < max_objects - 1 && object[i]->GetStatus(); ++i) {
            if (object[i]->GetStatus() == hunt_grazing || object[i]->GetStatus() == hunt_paused) {
                object[i]->SetStatus(hunt_moving);
                if (object[i]->x + object[i]->width / 2 > 289)
                    object[i]->SetDirection(0);
                else
                    object[i]->SetDirection(1);
            }
        }

        // Count the round even when the sound option is off.
        if (Main::soundOn) {
            sndPlaySound(NULL, 0);
            sndPlaySound((LPCSTR)gunshot, SND_ASYNC | SND_MEMORY);
        }
        --shots;
        ++bullets_used;
        scare_timer = timeGetTime();
    }
}

void Hunt::CheckHit()
{
    int i, obj = -1;
    // df selects a frame and p is the depth offset from the top edge.
    int df[] = { 3, 3, 0, 4, 3, 3, 3, 8, 10, 10 };
    int p[] = { 18, 15, 37, 32, 41, 32, 35, 22, 10, 6 };

    // The projectile occupies a slot in the same list as the animals.
    for (i = 0; i < max_objects - 1 && object[i]->GetStatus(); ++i) {
        if (object[i]->GetStatus() == hunt_bullet)
            obj = i;
    }

    if (obj == -1)
        return;

    int hit = 0;
    for (i = obj - 1; !hit && i >= 0; --i) {
        // Test the frontmost opaque pixel first.
        if (object[i]->x <= bullet_end_x && (int)(object[i]->x + object[i]->width) > bullet_end_x + 5 &&
            object[i]->y <= bullet_end_y && (int)(object[i]->y + object[i]->height) > bullet_end_y + 5) {

            int x = bullet_end_x - object[i]->x + 2;
            int y = bullet_end_y - object[i]->y + 2;

            int pix = object[i]->GetPixel(x, y);
            if (pix != -1 && object[i]->GetTransparentColor() != pix) {
                if ((object[i]->GetStatus() == hunt_moving ||
                     object[i]->GetStatus() == hunt_paused ||
                     object[i]->GetStatus() == hunt_grazing) &&
                    object[i]->GetId() != hunt_tumbleweed) {

                    object[i]->SetCurrentFrame(df[object[i]->GetId()]);
                    object[i]->SetStatus(hunt_falling);
                    object[i]->SetDepth(object[i]->y + p[object[i]->GetId()]);
                    if (object[i]->GetId() >= hunt_first_bird)
                        object[i]->endy = 150 - object[i]->y + 80;

                    // The CD spells the minimum weight array min_wieght.
                    int min_wieght[] = { 1, 1, 0, 250, 35, 20, 175, 90, 1, 1 };
                    int vary_weight[] = { 2, 1, 0, 270, 25, 10, 180, 30, 3, 1 };
                    food_shot += min_wieght[object[i]->GetId()] + random(vary_weight[object[i]->GetId()]);
                    if (Main::soundOn)
                        if (object[i]->GetId() < hunt_first_bird) {
                            sndPlaySound(NULL, 0);
                            if (object[i]->GetId() == hunt_rabbit || object[i]->GetId() == hunt_squirrel || object[i]->GetId() == hunt_pronghorn)
                                sndPlaySound((LPCSTR)smhitsnd, SND_ASYNC | SND_MEMORY);
                            else
                                sndPlaySound((LPCSTR)hitsnd, SND_ASYNC | SND_MEMORY);
                        }
                }

                hit = 1;
            }
        }
    }

}

// HUNTING.CPP, lines 1180-1243.
// Run the modeless dialog until the hunt ends or the application quits.
// Leave WM_QUIT on the queue so the outer message loop can see it.
int Hunt::HuntMessageLoop(HWND hNonModalDlg)
{
    MSG msg;
    int flag = 1;

    // Three flags control this loop.
    //   hunt_done ends the loop on Stop, timeout or WM_QUIT.
    //   animate is cleared by pause messages and set again on resume.
    //   start_animation waits for PaintHuntDlg to draw the first view.

    // The CD loop never reads cycle_tic. This reset is a best guess.

    cycle_tic = 0;

    unsigned long begin_hunt = timeGetTime();

    while (!hunt_done) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE)) {
            if (msg.message == WM_QUIT) {
                hunt_done = 1;
                flag = 0;
            } else {
                PeekMessage(&msg, NULL, 0, 0, PM_REMOVE);
                if (!TranslateAccelerator(msg.hwnd, Main::hAccelerators, &msg))
                    if (!IsDialogMessage(hNonModalDlg, &msg)) {
                        TranslateMessage(&msg);
                        DispatchMessage(&msg);
                    }
            }

        } else {
            if (animate == 1) {
                unsigned long hunt_timer = timeGetTime();
                if (Main::huntTime * 1000 <= hunt_timer - begin_hunt)
                    hunt_done = 1;
            }

            if (animate == 1 && start_animation == 1)
                AddAnimal();

            // Update the scene only when the message queue is empty.
            if (start_animation == 1 && animate == 1) {
                unsigned long timer = timeGetTime();

                // The CD samples the clock here and records timer as a local,
                // distinct from hunt_timer above. Its value goes unused.
                // There is no test against cycle_tic before these calls.

                // One idle pass can check the same sprite several times.
                // With two active objects, for instance, MoveBullet runs
                // once before MoveAnimal, once for each object in its loop
                // and once more when MoveAnimal returns. Each call checks
                // the elapsed time against the last frame drawn.

                // A timeout above takes effect on the next loop test.

                MoveBullet(huntDC);
                MoveAnimal(huntDC);
                MoveBullet(huntDC);
            }
        }
    }
    return flag;
}

// HUNTING.CPP, lines 1255-1437.

void InitHuntDlg(HWND hDlg);
void PaintHuntDlg(HWND hDlg);

// InitHuntDlg stores the Hunt pointer in DWL_USER. The dialog keeps it
// until WM_DESTROY, including while the inner message loop runs.

// Route mouse and timer messages to the current hunt. The parent
// receives the results synchronously before the dialog frees the record.
int far pascal HuntDlgProc(HWND hDlg, unsigned int iMessage, unsigned int wParam, long lParam)
{
    int i;
    long retval;
    Hunt *hunting;

    switch (iMessage) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitHuntDlg(hDlg);
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        return FALSE;

    case WM_DESTROY:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        timeEndPeriod(HUNT_TIMER_RESOLUTION);
        ReleaseDC(hDlg, hunting->huntDC);
        delete hunting;
        return TRUE;

    case OTM_PAUSE:
    case OTM_PAUSE_AUDIO:
        sndPlaySound(NULL, 0);
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        hunting->animate = 0;
        return TRUE;
    // The menu and the main window can each suspend the animation.
    case OTM_MENU_CLOSE:
    case OTM_RESTART_TIMER:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        hunting->animate = 1;
        return TRUE;

    case WM_NCHITTEST:
        // Only the HTCLIENT branch fetches hunting, even though both branches use it.
        retval = DefWindowProc(hDlg, iMessage, wParam, lParam);
        if (retval == HTCLIENT) {
            hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
            hunting->hit = HTCLIENT;
            if (hunting->start_animation == 1) {
                POINT pt = MAKEPOINT(lParam);
                ScreenToClient(hDlg, &pt);
                if (pt.x > 20 && pt.x < 599 &&
                    pt.y > 30 && pt.y < 335) {
                    hunting->hit = kHuntCursor;
                } else
                    hunting->hit = kArrowCursor;
            } else
                hunting->hit = kArrowCursor;
        } else
            hunting->hit = 0;
        return FALSE;
    // WM_NCHITTEST chose the cursor using the edges of the hunting picture.
    case WM_SETCURSOR:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        retval = 0;
        if (hunting->hit == kHuntCursor)
            SetCursor(hunting->gun_sight);
        else if (hunting->hit == kArrowCursor)
            SetCursor(hunting->arrow);
        else
            retval = DefWindowProc(hDlg, iMessage, wParam, lParam);
        return TRUE;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        hunting->bullet_end_x = LOWORD(lParam);
        hunting->bullet_end_y = HIWORD(lParam);
        hunting->FireGun();
        return TRUE;

    case WM_ERASEBKGND:
        RECT rect;
        SelectPalette(wParam, Main::hPal, 0);
        GetClientRect(hDlg, &rect);
        FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        return Main::hBackBrush;
    // Repaint the background first, then restore the sprites using a fresh display context.
    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        ReleaseDC(hDlg, hunting->huntDC);
        PaintHuntDlg(hDlg);
        hunting->huntDC = GetDC(hDlg);
        SelectPalette(hunting->huntDC, Main::hPal, 0);
        RealizePalette(hunting->huntDC);
        for (i = 0; i < max_objects; ++i)
            hunting->RefreshObjects(hunting->huntDC, i);

        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    // Moving keeps the same terrain and weather, but advances to another view.
    case WM_COMMAND:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case HUNT_MOVE_ID:
            ++hunting->background_frame;
            if (hunting->background_frame > 2)
                hunting->background_frame = 0;
            if (hunting->background)
                delete hunting->background;
            hunting->background = new Image(Main::hSuppInst,
                back_width,
                back_height,
                hunting->hunt_background + hunting->background_frame);
            hunting->background->DrawImage(hunting->huntDC, back_x, back_y);

            // A new view starts with an empty list.
            for (i = 0; i < max_objects; ++i)
                hunting->object[i]->SetStatus(hunt_unused);

            hunting->scare_timer = 0;
            break;
        case HUNT_STOP_ID:
            hunting->hunt_done = 1;
            break;
        default:
            break;
        }
        return TRUE;

    case WM_DRAWITEM:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        // Keep the declaration separate so the next case can bypass the assignment.
        LPDRAWITEMSTRUCT dis; dis = (LPDRAWITEMSTRUCT)lParam;
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == HUNT_MOVE_ID)
                hunting->moveBtnUp.Display(dis->hDC);
            else
                hunting->stopBtnUp.Display(dis->hDC);

            break;

        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {

                if (wParam == HUNT_MOVE_ID)
                    hunting->moveBtnDown.Display(dis->hDC);
                else
                    hunting->stopBtnDown.Display(dis->hDC);

            } else {

                if (wParam == HUNT_MOVE_ID)
                    hunting->moveBtnUp.Display(dis->hDC);
                else
                    hunting->stopBtnUp.Display(dis->hDC);
            }

            break;
        }
        return TRUE;
    case OTM_START_HUNT:
        hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);
        // Only a completed hunt reports food and ammunition to the parent.
        if (hunting->HuntMessageLoop(Main::hNonModalDlg) == 1) {
            HuntResultsInfo *hr;
            hr = new HuntResultsInfo;
            hr->bulletsUsed = hunting->GetBulletsUsed();
            hr->poundsShot = hunting->GetPoundsShot();

            SendMessage(GetParent(hDlg), OTM_HUNT_RESULTS, 0, (long)hr);
            PostMessage(GetParent(hDlg), OTM_SHOW_TRAIL, 0, 0);
            delete hr;
        }
        return TRUE;
    }
    return FALSE;
}

// HUNTING.CPP, lines 1442-1500.
// The CD pushes resource and null pointers in two words. The packed
// dialog coordinates and window data use 32-bit operations.
void InitHuntDlg(HWND hDlg)
{
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;
    HCURSOR hCurCursor;
    Hunt *hunting;

    // Keep the previous cursor until the dialog is ready.
    hCurCursor = LoadCursor(NULL, IDC_WAIT);
    hCurCursor = SetCursor(hCurCursor);

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Inset the dialog ten pixels on each side of the parent client area.
    // MapDlgControl below uses dialog units for the child controls.

    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // Scale the controls from dialog units to screen pixels.
    MapDlgControl(hDlg, HUNT_MOVE_ID, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, HUNT_STOP_ID, dlgXUnit, dlgYUnit);

    // The dialog owns the scene object until WM_DESTROY.
    if (!(hunting = new Hunt)) {
        MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "InitHuntDlg", 0);
        PostQuitMessage(0);
        return;
    }

    // Each owner-drawn button has separate pressed and released images.
    hunting->moveBtnUp.LoadRes(Main::hInstance, HUNT_MOVE_UP);
    hunting->moveBtnDown.LoadRes(Main::hInstance, HUNT_MOVE_DOWN);
    hunting->stopBtnUp.LoadRes(Main::hInstance, HUNT_STOP_UP);
    hunting->stopBtnDown.LoadRes(Main::hInstance, HUNT_STOP_DOWN);

    hunting->start_animation = 0;
    hunting->animate = 1;
    timeBeginPeriod(HUNT_TIMER_RESOLUTION);

    hunting->huntDC = GetDC(hDlg);
    SelectPalette(hunting->huntDC, Main::hPal, 0);
    RealizePalette(hunting->huntDC);

    hunting->hunt_done = 0;

    SetWindowLong(hDlg, DWL_USER, (long)hunting);

    // Restore the cursor that was active before initialization.
    SetCursor(hCurCursor);
}

// HUNTING.CPP, lines 1505-1528.
// Recreate the selected background before the dialog redraws its sprites.
// The first successful paint also lets the message loop begin animating.
void PaintHuntDlg(HWND hDlg)
{
    PAINTSTRUCT ps;
    HDC hDC;
    Hunt *hunting;

    hunting = (Hunt *)GetWindowLong(hDlg, DWL_USER);

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    if (hunting->background)
        delete hunting->background;

    hunting->background = new Image(Main::hSuppInst,
                                    back_width, back_height,
                                    hunting->hunt_background + hunting->background_frame);
    hunting->background->DrawImage(hDC, back_x, back_y);

    hunting->start_animation = 1;

    EndPaint(hDlg, &ps);
}
