CUserGame::CUserGame()
{
    strcpy(mecc, Company);
    strcpy(productname, GameName);
    strcpy(version, GameFormatVersion);
}

/*
 * USERGAME.CPP, lines 161-170.
 *
 * Validate the saved game's
 * identifiers.
 *
 * Return one when all three checks pass. A difference
 * in either name rejects the record, even when the
 * format is familiar.
 *
 * The version check uses the ordering of the text
 * itself. It permits earlier strings and rejects
 * later ones. It does not parse major or minor
 * version numbers.
 */
int CUserGame::GameOK()
{
    int badco = strcmp(mecc, Company);
    int badname = strcmp(productname, GameName);
    int badver = strcmp(version, GameFormatVersion) > 0;

    if (badco || badname || badver)
        return 0;
    return 1;
}
