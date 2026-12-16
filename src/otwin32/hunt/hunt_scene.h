#ifndef OTWIN_HUNT_SCENE_H
#define OTWIN_HUNT_SCENE_H

// Background selects a group of six raw images in OREGON32.DLL.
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

// The CD groups views by tens. Pond, creek and foothills are adjacent,
// then the dry mesas interrupt the sequence before the river.
// A wet group can still have a dry view, such as the third pond picture.
static inline int IsDryScene(int scene)
{
    return scene < HUNT_POND || (scene >= HUNT_MESAS && scene < HUNT_RIVER) ||
           scene >= HUNT_MEADOW;
}

#endif
