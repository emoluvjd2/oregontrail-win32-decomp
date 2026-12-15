int Hunt::CheckWater(int obj)
{
    // cb selects the shoreline. Snow variants use the same water boundaries.
    int cb = hunt_background + background_frame;
    int dir = object[obj]->GetDirection();
    int x = object[obj]->x;
    int y = object[obj]->y + object[obj]->height;

    // No part of these backgrounds is water.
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

    // The visible part of this frame may be entirely dry.
    return 0;
}
