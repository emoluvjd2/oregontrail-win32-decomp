// HUNTING.CPP, lines 434-644.
// Turn the animal at obstacles specific to this frame. Return zero when
// it has left the scene and its slot has been removed from the active list.
int Hunt::CheckAnimalBounds(int obj)
{
    int cb = hunt_background + background_frame;
    int dir = object[obj]->direction;
    int x = object[obj]->x;
    int y = object[obj]->y + object[obj]->height;

    if (cb < 0x4b1e || (cb >= 0x4b3c && cb < 0x4b46) || cb >= 0x4b50 ||
        object[obj]->id >= 8)
        goto check_outer_boundary;

    if (cb == 0x4b1e || cb == 0x4b21) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 340)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b1f || cb == 0x4b22) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 165)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b28 || cb == 0x4b2b) {
        if (dir == 1 && x < 205 && x > 75)
            object[obj]->SetDirection(0);
        if (dir == 0 && x + object[obj]->width > 75 && x + object[obj]->width < 205)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b29 || cb == 0x4b2c) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 450)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b2a || cb == 0x4b2d) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 310)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b32 || cb == 0x4b35) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 500)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b33 || cb == 0x4b36) {
        if (dir == 1 && x < 205 && x > 75)
            object[obj]->SetDirection(0);
        if (dir == 0 && x + object[obj]->width > 75 && x + object[obj]->width < 205)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b34 || cb == 0x4b37) {
        if (dir == 1 && x > 580) {
            RemoveObject(obj);
            return 0;
        }
        if (dir == 0 && x + object[obj]->width > 450)
            object[obj]->SetDirection(1);
    }

    if (cb == 0x4b46 || cb == 0x4b49) {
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

    if (cb == 0x4b47 || cb == 0x4b4a) {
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

    if (cb == 0x4b48 || cb == 0x4b4b) {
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

check_outer_boundary:
    if ((object[obj]->direction == 1 && object[obj]->x < -80) ||
        (object[obj]->direction == 0 && object[obj]->x > 660)) {
        RemoveObject(obj);
        return 0;
    } else
        return 1;
}
