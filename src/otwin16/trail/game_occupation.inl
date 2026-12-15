void CUserGame::InitOccupation(short occ)
{
    Occupation = occ;
    switch (occ) {

    case banker:
        Money = bankermoney;
        break;

    case blacksmith:
        Money = blacksmithmoney;
        break;

    case carpenter:
        Money = carpentermoney;
        break;

    case doctor:
        Money = doctormoney;
        break;

    case farmer:
        Money = farmermoney;
        break;

    case merchant:
        Money = merchantmoney;
        break;

    case saddlemaker:
        Money = saddlemakermoney;
        break;

    case teacher:
        Money = teachermoney;
        break;

    default:
        printf(OT_TEXT_INVALID_JOB);
    }

    LoadString(Main::hInstance, 160 + occ, (LPSTR)OccupationWord, sizeof(OccupationWord));

    // The occupation label is saved with the party.
}
