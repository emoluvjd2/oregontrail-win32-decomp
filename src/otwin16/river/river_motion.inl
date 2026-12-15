// The intact ferry and floating wagon take the same path.
// Both move every other tick, one pixel up for every two to the left.
// Borland emits a separate method for each crossing.
void RiverCrossClass::MoveFerryOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

// A caulked wagon floats across without changing its frame.
// The moving banks provide the rest of the motion.

void RiverCrossClass::MoveFloatOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}
