// STORE.CPP. Prices and inventory for the current landmark.
void FillStoreFields(HWND hDlg, int firstShop)
{
    char text[100];
    int i;
    int argList[2];

    if (CLandmark::landmark->GetName() != CLandmark::landmark->GetName(0)) {
        memset(text, 0, sizeof text);
        LoadString(Main::hSuppInst, CLandmark::landmark->GetName(), text, sizeof text - 1);
        strcat(text, " General Store");
        SetWindowText(GetDlgItem(hDlg, storeTitle), text);
    }

    // The first shop shows capacity instead of current supplies.
    if (firstShop) {
        memset(text, 0, sizeof text);
        _itoa(oxenmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + ox), text);

        memset(text, 0, 10);
        _itoa(clothesmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + clothes), text);

        memset(text, 0, 10);
        _itoa(bulletsmax / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + bullet), text);

        memset(text, 0, 10);
        _itoa(wheelmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + wheel), text);

        memset(text, 0, 10);
        _itoa(axlemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + axle), text);

        memset(text, 0, 10);
        _itoa(tonguemax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + tongue), text);

        memset(text, 0, 10);
        _itoa(foodmax, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + food), text);
    } else {
        SetWindowText(GetDlgItem(hDlg, columnHeading), "Have");

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetOxen(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + ox), text);

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetClothing(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + clothes), text);

        memset(text, 0, sizeof text);
        _itoa((CUserGame::usergame->GetBullets() + 19) / 20, text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + bullet), text);

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetWheels(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + wheel), text);

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetAxles(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + axle), text);

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetTongues(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + tongue), text);

        memset(text, 0, sizeof text);
        _itoa(CUserGame::usergame->GetTotalFood(), text, 10);
        SetWindowText(GetDlgItem(hDlg, inventory + food), text);
    }

    for (i = 0; i < numsupplies; ++i) {
        LoadString(Main::hInstance, 500 + i, text, sizeof text);
        SetWindowText(GetDlgItem(hDlg, itemName + i), text);

        // Ammunition is sold by the box of twenty.
        if (i == bullet) {
            argList[0] = CLandmark::landmark->GetCost(i, 20) / 100;
            argList[1] = CLandmark::landmark->GetCost(i, 20) % 100;
        } else {
            argList[0] = CLandmark::landmark->GetCost(i, 1) / 100;
            argList[1] = CLandmark::landmark->GetCost(i, 1) % 100;
        }
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, unitPrice + i), text);
    }

    argList[0] = CUserGame::usergame->GetMoney() / 100;
    argList[1] = CUserGame::usergame->GetMoney() % 100;
    wvsprintf(text, "$%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, storeCash), text);
}
