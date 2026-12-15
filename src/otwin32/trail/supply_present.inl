// A supply list can include goods and individual party members.
int CSupplyList::SomethingThere()
{
    short i;
    int there = 0;
    for (i = 0; i < people + peoplemax; ++i) {
        if (sl[i])
            there = 1;
    }
    return there;
}
