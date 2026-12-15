// TRVDLG.CPP, lines 910-967. Display supplies and their weights.
    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 501, text, sizeof(text));
    strcat(text, " (");
    _itoa(3, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kClothingItem), text);
    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetClothing(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kClothingCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 502, text, sizeof(text));
    strcat(text, " (");
    _itoa(2, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kBulletsItem), text);
    memset(text, 0, sizeof(text));
    _itoa((CUserGame::usergame->GetBullets() + 19) / 20, text, 10);
    SetWindowText(GetDlgItem(hDlg, kBoxCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 503, text, sizeof(text));
    strcat(text, " (");
    _itoa(40, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kWheelsItem), text);
    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetWheels(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kWheelCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 504, text, sizeof(text));
    strcat(text, " (");
    _itoa(70, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kAxlesItem), text);
    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetAxles(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kAxleCount), text);

    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 505, text, sizeof(text));
    strcat(text, " (");
    _itoa(50, (LPSTR)text + strlen(text), 10);
    strcat(text, " lbs each)");
    SetWindowText(GetDlgItem(hDlg, kTonguesItem), text);
    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetTongues(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kTongueCount), text);

    strcpy(text, "Food");
    SetWindowText(GetDlgItem(hDlg, kFoodItem), text);
    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetTotalFood(), text, 10);
    SetWindowText(GetDlgItem(hDlg, kFoodCount), text);

    PostMessage(GetDlgItem(hDlg, kDropQuantity), EM_LIMITTEXT, 4, 0);
