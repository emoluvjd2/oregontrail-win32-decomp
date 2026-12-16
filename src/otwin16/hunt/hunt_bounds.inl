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
