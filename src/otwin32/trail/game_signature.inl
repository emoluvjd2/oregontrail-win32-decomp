// USERGAME.CPP, lines 139-144.
CUserGame::CUserGame()
{
    strcpy(mecc, Company);
    strcpy(productname, GameName);
    strcpy(version, GameFormatVersion);
}

// USERGAME.CPP, lines 161-170.
// Company and title must match exactly. A version that sorts after this one is too new.
int CUserGame::GameOK()
{
    int badco = strcmp(mecc, Company);
    int badname = strcmp(productname, GameName);
    int badver = strcmp(version, GameFormatVersion) > 0;

    if (badco || badname || badver)
        return 0;
    return 1;
}
