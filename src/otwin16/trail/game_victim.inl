short CUserGame::GetVictim()
{
    short alive[peoplemax] = { 0, 0, 0, 0, 0 };
    short i;
    short j = 0;
    // Slot zero is the leader. Choose a living companion if possible.
    for (i = 1; i < peoplemax; ++i) {
        if (GetHealthCondition(i) != dead)
            alive[j++] = i;
    }
    if (!j)
        return 0;
    else
        return alive[random(j)];
}
