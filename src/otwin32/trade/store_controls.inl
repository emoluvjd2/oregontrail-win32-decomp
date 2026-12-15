// STORE.CPP. Field layout and purchase totals.
const long fieldStyle = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY;

void MapStoreControls(HWND hDlg, int firstShop)
{
    int i, dlgXUnit, dlgYUnit;
    char text[10];

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    MapDlgControl(hDlg, storeTitle, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, columnHeading, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, columnHeading + 1, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, columnHeading + 2, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, columnHeading + 3, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, columnHeading + 4, dlgXUnit, dlgYUnit);

    i = 0;
    goto checkRow;

mapRow:
    MapDlgControl(hDlg, inventory + i, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, inventory + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    SetWindowLong(GetDlgItem(hDlg, inventory + i), GWL_STYLE, fieldStyle | ES_RIGHT);

    MapDlgControl(hDlg, itemName + i, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, itemName + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    SetWindowLong(GetDlgItem(hDlg, itemName + i), GWL_STYLE, fieldStyle);

    MapDlgControl(hDlg, unitPrice + i, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, unitPrice + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    SetWindowLong(GetDlgItem(hDlg, unitPrice + i), GWL_STYLE, fieldStyle | ES_RIGHT);

    MapDlgControl(hDlg, itemTotal + i, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, itemTotal + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    SetWindowLong(GetDlgItem(hDlg, itemTotal + i), GWL_STYLE, fieldStyle | ES_RIGHT);
    ++i;
checkRow:
    if (i < numsupplies)
        goto mapRow;

    // Limit each edit box to the number of digits in its maximum quantity.
    MapDlgControl(hDlg, quantity + ox, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + ox), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(oxenmax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + ox), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + clothes, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + clothes), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(clothesmax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + clothes), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + bullet, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + bullet), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(bulletsmax / 20, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + bullet), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + wheel, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + wheel), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(wheelmax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + wheel), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + axle, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + axle), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(axlemax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + axle), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + tongue, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + tongue), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(tonguemax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + tongue), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, quantity + food, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, quantity + food), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    _itoa(foodmax, text, 10);
    SendMessage(GetDlgItem(hDlg, quantity + food), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, 1580, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, storeTotal, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, 1582, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, storeCash, dlgXUnit, dlgYUnit);
    if (firstShop)
        MapDlgControl(hDlg, explainButton, dlgXUnit, dlgYUnit);
    else
        ShowWindow(GetDlgItem(hDlg, explainButton), SW_HIDE);
    MapDlgControl(hDlg, buyButton, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, cancelButton, dlgXUnit, dlgYUnit);
}

// Convert boxes of ammunition to 20 bullets apiece for pricing.
// Keep totals in cents until formatting them for display.
void UpdateStoreTotals(HWND hDlg)
{
    BOOL trans;
    int i;
    long subTotals[numsupplies], total;
    int argList[2];
    char text[9];

    total = 0;
    for (i = 0; i < numsupplies; ++i) {
        if (i == bullet)
            subTotals[i] =
                CLandmark::landmark->GetCost(i, GetDlgItemInt(hDlg, quantity + i, &trans, FALSE) * 20);
        else
            subTotals[i] =
                CLandmark::landmark->GetCost(i, GetDlgItemInt(hDlg, quantity + i, &trans, FALSE));

        memset(text, 0, sizeof text);
        argList[0] = subTotals[i] / 100;
        argList[1] = subTotals[i] % 100;
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, itemTotal + i), text);
        total += subTotals[i];
    }

    argList[0] = total / 100;
    argList[1] = total % 100;
    wvsprintf(text, "%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, storeTotal), text);
}
