// HUNTING.CPP, lines 434-644.
// Turn the animal at obstacles specific to this frame. Return zero when
// it has left the scene and its slot has been removed from the active list.
int Hunt::CheckAnimalBounds(int obj)
{
    int scene = CurrentBackground();
    int direction = object[obj]->direction;
    int left = object[obj]->x;
    int feet = object[obj]->y + object[obj]->height;

    if (IsDryScene(scene) || object[obj]->id >= hunt_first_bird)
        goto check_outer_boundary;

    // A land animal turns when its leading edge enters the water.
    // Use its direction on entry throughout the test. Birds can fly over.
    if (scene == POND_RIGHT || scene == POND_RIGHT_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 340)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == POND_WIDE || scene == POND_WIDE_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 165)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == CREEK_LEFT || scene == CREEK_LEFT_SNOW) {
        if (direction == hunt_left && left < 205 && left > 75)
            object[obj]->SetDirection(hunt_right);
        if (direction == hunt_right && left + object[obj]->width > 75 && left + object[obj]->width < 205)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == CREEK_RIGHT || scene == CREEK_RIGHT_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 450)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == CREEK_WIDE || scene == CREEK_WIDE_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 310)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == FOOTHILLS_FAR || scene == FOOTHILLS_FAR_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 500)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == FOOTHILLS_CENTER || scene == FOOTHILLS_CENTER_SNOW) {
        if (direction == hunt_left && left < 205 && left > 75)
            object[obj]->SetDirection(hunt_right);
        if (direction == hunt_right && left + object[obj]->width > 75 && left + object[obj]->width < 205)
            object[obj]->SetDirection(hunt_left);
    }

    if (scene == FOOTHILLS_NEAR || scene == FOOTHILLS_NEAR_SNOW) {
        if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
            RemoveObject(obj);
            return 0;
        }
        if (direction == hunt_right && left + object[obj]->width > 450)
            object[obj]->SetDirection(hunt_left);
    }

    // Each river view has five bands of shoreline below the horizon.
    // The row at an exact boundary belongs to the band above it.
    if (scene == RIVER_BEND || scene == RIVER_BEND_SNOW) {
        if (feet > 240) {
            if (direction == hunt_left && left < 560 && left > 270)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 270 && left + object[obj]->width < 560)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 220) {
            if (direction == hunt_left && left < 500 && left > 240)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 240 && left + object[obj]->width < 500)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 200) {
            if (direction == hunt_left && left < 430 && left > 210)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 210 && left + object[obj]->width < 430)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 180) {
            if (direction == hunt_left && left < 350 && left > 200)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 200 && left + object[obj]->width < 350)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 160) {
            if (direction == hunt_left && left < 300 && left > 180)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 180 && left + object[obj]->width < 300)
                object[obj]->SetDirection(hunt_left);
        }
    }

    if (scene == RIVER_RIGHT || scene == RIVER_RIGHT_SNOW) {
        if (feet > 240) {
            if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
                RemoveObject(obj);
                return 0;
            }
            if (direction == hunt_right && left + object[obj]->width > 460)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 220) {
            if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
                RemoveObject(obj);
                return 0;
            }
            if (direction == hunt_right && left + object[obj]->width > 430)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 200) {
            if (direction == hunt_left && left > HUNT_BACK_WIDTH) {
                RemoveObject(obj);
                return 0;
            }
            if (direction == hunt_right && left + object[obj]->width > 400)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 180) {
            if (direction == hunt_left && left < 540 && left > 390)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 390 && left + object[obj]->width < 540)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 160) {
            if (direction == hunt_left && left < 490 && left > 370)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 370 && left + object[obj]->width < 490)
                object[obj]->SetDirection(hunt_left);
        }
    }

    if (scene == RIVER_LEFT || scene == RIVER_LEFT_SNOW) {
        if (feet > 240) {
            if (direction == hunt_left && left < 410 && left > 120)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 120 && left + object[obj]->width < 410)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 220) {
            if (direction == hunt_left && left < 350 && left > 90)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 90 && left + object[obj]->width < 350)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 200) {
            if (direction == hunt_left && left < 280 && left > 60)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 60 && left + object[obj]->width < 280)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 180) {
            if (direction == hunt_left && left < 200 && left > 50)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 50 && left + object[obj]->width < 200)
                object[obj]->SetDirection(hunt_left);
        } else if (feet > 160) {
            if (direction == hunt_left && left < 150 && left > 30)
                object[obj]->SetDirection(hunt_right);
            if (direction == hunt_right && left + object[obj]->width > 30 && left + object[obj]->width < 150)
                object[obj]->SetDirection(hunt_left);
        }
    }

check_outer_boundary:
    // A turn can change direction above. Re-read it before retiring a
    // sprite more than 80 pixels beyond the corresponding edge.
    if ((object[obj]->direction == hunt_left && object[obj]->x < -80) ||
        (object[obj]->direction == hunt_right && object[obj]->x > HUNT_BACK_WIDTH + 80)) {
        RemoveObject(obj);
        return 0;
    } else
        return 1;
}
