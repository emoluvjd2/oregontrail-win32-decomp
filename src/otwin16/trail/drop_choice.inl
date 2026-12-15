    int num;
    int item;
    BOOL retval = TRUE;
    signed char amount[5];

    // A blank quantity converts to zero.
    GetWindowText(GetDlgItem(hDlg, kDropQuantity), amount, sizeof(amount));
    num = atoi(amount);

    // The six radio buttons correspond to the item order above.
    item = 0;
    while (item < 6 &&
           !SendMessage(GetDlgItem(hDlg, kClothingItem + item), BM_GETCHECK, 0, 0))
        ++item;

    // The error strings have an extra entry for oxen at the start.
    switch (item) {

    case kDropClothing:
        if (num > Game::usergame->GetClothing()) {
            DropErrorMessage(kDropClothing + 1, hDlg);
            retval = FALSE;
        } else {
            Game::usergame->SetClothing(Game::usergame->GetClothing() - num);
        }
        break;

    case kDropBullets: {
        if (num > (Game::usergame->GetBullets() + 19) / 20) {
            DropErrorMessage(kDropBullets + 1, hDlg);
            retval = FALSE;
        } else if (num == (Game::usergame->GetBullets() + 19) / 20) {
            // The last box can contain fewer than twenty rounds.
            Game::usergame->SetBullets(0);
        } else {
            // Otherwise every discarded box is full.
            Game::usergame->SetBullets(Game::usergame->GetBullets() - num * 20);
        }
        break;
    }
    case kDropWheels:
        if (num > Game::usergame->GetWheels()) {
            DropErrorMessage(kDropWheels + 1, hDlg);
            retval = FALSE;
        } else {
            Game::usergame->SetWheels(Game::usergame->GetWheels() - num);
        }
        break;

    case kDropAxles:
        if (num > Game::usergame->GetAxles()) {
            DropErrorMessage(kDropAxles + 1, hDlg);
            retval = FALSE;
        } else {
            Game::usergame->SetAxles(Game::usergame->GetAxles() - num);
        }
        break;

    case kDropTongues:
        if (num > Game::usergame->GetTongues()) {
            DropErrorMessage(kDropTongues + 1, hDlg);
            retval = FALSE;
        } else {
            Game::usergame->SetTongues(Game::usergame->GetTongues() - num);
        }
        break;

    case kDropFood:
        int perishableFood;
        if (num > Game::usergame->GetTotalFood()) {
            DropErrorMessage(kDropFood + 1, hDlg);
            retval = FALSE;
        } else {
            // Use perishable food first. The dialog reports the remaining quantity.
            if ((perishableFood = Game::usergame->GetPerishableFood()) > 0) {
                if (perishableFood > num) {
                    Game::usergame->SetPerishableFood(Game::usergame->GetPerishableFood() - num);
                } else {
                    num -= Game::usergame->GetPerishableFood();
                    Game::usergame->SetPerishableFood(0);
                    Game::usergame->SetFood(Game::usergame->GetFood() - num);
                }
            } else {
                Game::usergame->SetFood(Game::usergame->GetFood() - num);
            }
        }
        break;

    default:
        if (num > 0) {
            OTMessageBox(hDlg, OT_TEXT_PICK_ITEM, "", MB_OK);
            retval = FALSE;
        }
        break;
    }

    if (item >= 0 && item < 6 && num > 0)
        dropInfo->item = item + 1;
    else
        dropInfo->item = -1;
    dropInfo->qty = num;

    return retval;
