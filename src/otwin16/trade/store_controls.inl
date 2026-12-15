// STORE.CPP. Field layout and purchase totals.
// The quantity column stays editable. Other columns are read-only.

void MapStoreControls(HWND hDlg, int firstShop)
{
    int i;
    int dlgXUnit, dlgYUnit;

    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    MapDlgControl(hDlg, STORE_TITLE, dlgXUnit, dlgYUnit);

    MapDlgControl(hDlg, STORE_HEADING, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 1, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 2, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 3, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_HEADING + 4, dlgXUnit, dlgYUnit);
#if __BORLANDC__ == 0x410
    for (i = 0; i < numsupplies; ++i) {
#else
    // BC5 emits a shorter conditional jump for a for loop. The CD
    // branches over a near jump back to the first column of the row.
    i = 0;
    goto checkRow;
mapRow:
    {
#endif
        MapDlgControl(hDlg, STORE_INVENTORY + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_INVENTORY + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_INVENTORY + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);

        MapDlgControl(hDlg, STORE_ITEM_NAME + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_ITEM_NAME + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_ITEM_NAME + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY);

        MapDlgControl(hDlg, STORE_UNIT_PRICE + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_UNIT_PRICE + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);

        MapDlgControl(hDlg, STORE_ITEM_TOTAL + i, dlgXUnit, dlgYUnit);
        SendMessage(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
        SetWindowLong(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), GWL_STYLE,
                      WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY | ES_RIGHT);
    }

#if __BORLANDC__ >= 0x500
    ++i;
checkRow:
    if (i < numsupplies)
        goto mapRow;
#endif
    // The field length follows the full capacity of the wagon.
    char text[10];
    // GetStoreInfo checks how much room is actually left.
    MapDlgControl(hDlg, STORE_QUANTITY + ox, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + ox), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(oxenmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + ox), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + clothes, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + clothes), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(clothesmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + clothes), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + bullet, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + bullet), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(bulletsmax / 20, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + bullet), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + wheel, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + wheel), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(wheelmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + wheel), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + axle, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + axle), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(axlemax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + axle), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + tongue, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + tongue), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(tonguemax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + tongue), EM_LIMITTEXT, strlen(text), 0L);

    MapDlgControl(hDlg, STORE_QUANTITY + food, dlgXUnit, dlgYUnit);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + food), WM_SETFONT, (WPARAM)Main::hSmallFont, 0L);
    memset(text, 0, sizeof text);
    itoa(foodmax, text, 10);
    SendMessage(GetDlgItem(hDlg, STORE_QUANTITY + food), EM_LIMITTEXT, strlen(text), 0L);

    // Only the first store offers the explanation dialog.
    MapDlgControl(hDlg, STORE_TOTAL_LABEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_TOTAL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_CASH_LABEL, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, STORE_CASH, dlgXUnit, dlgYUnit);
    if (firstShop)
        MapDlgControl(hDlg, BTN_EXPLAIN, dlgXUnit, dlgYUnit);
    else
        ShowWindow(GetDlgItem(hDlg, BTN_EXPLAIN), SW_HIDE);
    MapDlgControl(hDlg, BTN_BUY, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);
}

// Add up the bill in cents. The item and store totals both use
// the two words in argList to display dollars and cents.

void UpdateStoreTotals(HWND hDlg)
{
    BOOL trans;
    int i;
    long subTotals[numsupplies];
    long total;
    int argList[2];
    char text[9];

    total = 0;
    for (i = 0; i < numsupplies; ++i) {
        if (i == bullet)
            // GetCost expects individual units, but the dialog counts boxes.
            subTotals[i] =
                Route::landmark->GetCost(i, GetDlgItemInt(hDlg, STORE_QUANTITY + i, &trans, FALSE) * 20);
        else
            subTotals[i] =
                Route::landmark->GetCost(i, GetDlgItemInt(hDlg, STORE_QUANTITY + i, &trans, FALSE));

        memset(text, 0, sizeof text);
        argList[0] = subTotals[i] / 100;
        argList[1] = subTotals[i] % 100;
        wvsprintf(text, "%4d.%02d", (char *)argList);
        SetWindowText(GetDlgItem(hDlg, STORE_ITEM_TOTAL + i), text);
        total += subTotals[i];
    }
    argList[0] = total / 100;
    argList[1] = total % 100;
    wvsprintf(text, "%4d.%02d", (char *)argList);
    SetWindowText(GetDlgItem(hDlg, STORE_TOTAL), text);
}
