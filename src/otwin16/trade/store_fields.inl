// STORE.CPP. Prices and inventory for the current landmark.
void FillStoreFields(HWND hDlg, int firstShop)
{
    char text[100];
    int i;
    int argList[2];

    // A named landmark replaces the generic store title.
    if (Route::landmark->GetName() != Route::landmark->GetName(0)) {
        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, Route::landmark->GetName(), text, sizeof text - 1);
        strcat(text, " General Store");
        SetWindowText(GetDlgItem(hDlg, STORE_TITLE), text);
    }

    // The first shop shows capacity instead of current supplies.
    if (firstShop)
    {
        memset(text, 0, sizeof text);
        itoa(oxenmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + ox), text);
        memset(text, 0, 10);
        itoa(clothesmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + clothes), text);
        memset(text, 0, 10);
        itoa(bulletsmax / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + bullet), text);
        memset(text, 0, 10);
        itoa(wheelmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + wheel), text);
        memset(text, 0, 10);
        itoa(axlemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + axle), text);
        memset(text, 0, 10);
        itoa(tonguemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + tongue), text);
        memset(text, 0, 10);
        itoa(foodmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + food), text);
    } else {
        // Later stores display the supplies already on the wagon.
        SetWindowText(GetDlgItem(hDlg, STORE_HEADING), "Have");
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetOxen(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + ox), text);
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetClothing(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + clothes), text);
        memset(text, 0, sizeof text);
        // Count a partially filled box as a whole one.
        itoa((Game::usergame->GetBullets() + 19) / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + bullet), text);
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetWheels(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + wheel), text);
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetAxles(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + axle), text);
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetTongues(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + tongue), text);
        memset(text, 0, sizeof text);
        itoa(Game::usergame->GetTotalFood(), text, 10);
        SetWindowText(GetDlgItem(hDlg, STORE_INVENTORY + food), text);
    }

    // Display the local price in dollars and cents.
    for (i = 0; i < numsupplies; ++i)
    {
        LoadString(Main::hInstance, 500 + i, text, sizeof text);
        SetWindowText(GetDlgItem(hDlg, STORE_ITEM_NAME + i), text);

        if (i == bullet) {
            // Ammunition is sold by the box of twenty.
            argList[0] = Route::landmark->GetCost(i, 20) / 100;
            argList[1] = Route::landmark->GetCost(i, 20) % 100;
        } else {
            argList[0] = Route::landmark->GetCost(i, 1) / 100;
            argList[1] = Route::landmark->GetCost(i, 1) % 100;
        }
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), text);
    }

    // Savings are stored in cents.
    argList[0] = Game::usergame->GetMoney() / 100;
    argList[1] = Game::usergame->GetMoney() % 100;
    wvsprintf(text, "$%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, STORE_CASH), text);
}
