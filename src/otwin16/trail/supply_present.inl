
// Test the list after applying it to the wagon.
//
// A risk roll can succeed without removing any supplies. The random
// quantity can be zero, or the party might already have run out.
// A death in an earlier event can also leave a marked slot empty.
//
// DoFord uses the result to distinguish a tip from a tip with losses.
// A damaged ferry likewise has separate messages for the two cases.
//
// Include all travelers in the test. The party can lose someone
// without losing any cargo.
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
