// HUNTING.CPP, lines 646-770. The combined background ID (cb) selects
// the shoreline. Test the lower edge of the sprite against that scene.
// Snow variants reuse the same shoreline three frames later.
int Hunt::CheckWater(int obj)
{
    int cb = hunt_background + background_frame;
    AnimationObject *sprite = object[obj];
    int x = sprite->x;
    int y = sprite->y + sprite->height;

    if (cb < 0x4b1e || (cb >= 0x4b3c && cb < 0x4b46) || cb >= 0x4b50)
        return 0;
    else {
        if (cb == 0x4b1e || cb == 0x4b21) {
            if (x + object[obj]->width > 340)
                return 1;
        }

        if (cb == 0x4b1f || cb == 0x4b22) {
            if (x + object[obj]->width > 165)
                return 1;
        }

        if (cb == 0x4b28 || cb == 0x4b2b) {
            if (x + object[obj]->width > 75 && x + object[obj]->width < 205)
                return 1;
        }

        if (cb == 0x4b29 || cb == 0x4b2c) {
            if (x + object[obj]->width > 450)
                return 1;
        }

        if (cb == 0x4b2a || cb == 0x4b2d) {
            if (x + object[obj]->width > 310)
                return 1;
        }

        if (cb == 0x4b32 || cb == 0x4b35) {
            if (x + object[obj]->width > 500)
                return 1;
        }

        if (cb == 0x4b33 || cb == 0x4b36) {
            if (x + object[obj]->width > 75 && x + object[obj]->width < 205)
                return 1;
        }

        if (cb == 0x4b34 || cb == 0x4b37) {
            if (x + object[obj]->width > 450)
                return 1;
        }

        if (cb == 0x4b46 || cb == 0x4b49) {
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

        if (cb == 0x4b47 || cb == 0x4b4a) {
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

        if (cb == 0x4b48 || cb == 0x4b4b) {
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
    return 0;
}
