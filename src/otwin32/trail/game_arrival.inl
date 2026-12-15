// Credit the remaining miles on arrival at a landmark.
void CUserGame::Arrived()
{
    TotalMiles += MilesToNext;
    MilesToNext = 0;
}
