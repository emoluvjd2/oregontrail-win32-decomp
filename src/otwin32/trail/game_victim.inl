// USERGAME.CPP, lines 240-254. The wagon leader is only chosen as a last resort.
short CUserGame::GetVictim()
{
    short alive[peoplemax] = { 0, 0, 0, 0, 0 };
    short i;
    short j = 0;

    for (i = 1; i < peoplemax; ++i) {
        if (GetHealthCondition(i) != dead)
            alive[j++] = i;
    }
    if (!j)
        return 0;
    else
        return alive[random(j)];
}
