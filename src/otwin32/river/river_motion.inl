// RIVER.CPP, lines 152-169. Both crossings advance every other tick.
void RiverCrossClass::MoveFerryOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}

void RiverCrossClass::MoveFloatOK(unsigned long tics)
{
    if (tics % 2 == 0) {
        objects[crossing_obj]->x -= 2;
        --objects[crossing_obj]->y;
    }
}
