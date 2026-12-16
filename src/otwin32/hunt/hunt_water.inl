// HUNTING.CPP, lines 646-770. Test the lower right corner of a falling
// sprite. A return value of one tells MoveAnimal to play the splash and
// remove it. The Borland build calls the displayed resource ID cb.
int Hunt::CheckWater(int obj)
{
    int scene = CurrentBackground();
    AnimationObject *sprite = object[obj];
    int left = sprite->x;
    int feet = sprite->y + sprite->height;

    if (IsDryScene(scene))
        return 0;

    // These banks are vertical. The third pond view has no water.
    if (scene == POND_RIGHT || scene == POND_RIGHT_SNOW) {
        if (left + sprite->width > 340)
            return 1;
    }

    if (scene == POND_WIDE || scene == POND_WIDE_SNOW) {
        if (left + sprite->width > 165)
            return 1;
    }

    if (scene == CREEK_LEFT || scene == CREEK_LEFT_SNOW) {
        if (left + sprite->width > 75 && left + sprite->width < 205)
            return 1;
    }

    if (scene == CREEK_RIGHT || scene == CREEK_RIGHT_SNOW) {
        if (left + sprite->width > 450)
            return 1;
    }

    if (scene == CREEK_WIDE || scene == CREEK_WIDE_SNOW) {
        if (left + sprite->width > 310)
            return 1;
    }

    if (scene == FOOTHILLS_FAR || scene == FOOTHILLS_FAR_SNOW) {
        if (left + sprite->width > 500)
            return 1;
    }

    if (scene == FOOTHILLS_CENTER || scene == FOOTHILLS_CENTER_SNOW) {
        if (left + sprite->width > 75 && left + sprite->width < 205)
            return 1;
    }

    if (scene == FOOTHILLS_NEAR || scene == FOOTHILLS_NEAR_SNOW) {
        if (left + sprite->width > 450)
            return 1;
    }

    // The river widens toward the foreground. Pick a horizontal strip
    // by the height of the feet, then test the banks in that strip.
    // Strict comparisons leave the banks themselves on dry land.
    if (scene == RIVER_BEND || scene == RIVER_BEND_SNOW) {
        if (feet > 240) {
            if (left + sprite->width > 270 && left + sprite->width < 560)
                return 1;
        } else if (feet > 220) {
            if (left + sprite->width > 240 && left + sprite->width < 500)
                return 1;
        } else if (feet > 200) {
            if (left + sprite->width > 210 && left + sprite->width < 430)
                return 1;
        } else if (feet > 180) {
            if (left + sprite->width > 200 && left + sprite->width < 350)
                return 1;
        } else if (feet > 160) {
            if (left + sprite->width > 180 && left + sprite->width < 300)
                return 1;
        }
    }

    if (scene == RIVER_RIGHT || scene == RIVER_RIGHT_SNOW) {
        if (feet > 240) {
            if (left + sprite->width > 460)
                return 1;
        } else if (feet > 220) {
            if (left + sprite->width > 430)
                return 1;
        } else if (feet > 200) {
            if (left + sprite->width > 400)
                return 1;
        } else if (feet > 180) {
            if (left + sprite->width > 390 && left + sprite->width < 540)
                return 1;
        } else if (feet > 160) {
            if (left + sprite->width > 370 && left + sprite->width < 490)
                return 1;
        }
    }

    if (scene == RIVER_LEFT || scene == RIVER_LEFT_SNOW) {
        if (feet > 240) {
            if (left + sprite->width > 120 && left + sprite->width < 410)
                return 1;
        } else if (feet > 220) {
            if (left + sprite->width > 90 && left + sprite->width < 350)
                return 1;
        } else if (feet > 200) {
            if (left + sprite->width > 60 && left + sprite->width < 280)
                return 1;
        } else if (feet > 180) {
            if (left + sprite->width > 50 && left + sprite->width < 200)
                return 1;
        } else if (feet > 160) {
            if (left + sprite->width > 30 && left + sprite->width < 150)
                return 1;
        }
    }
    return 0;
}
