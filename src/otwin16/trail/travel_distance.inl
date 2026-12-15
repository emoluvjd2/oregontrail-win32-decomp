// Estimate the current position between the last mileage update
// and the next landmark. Clamp the distance at both ends, so the
// map cannot advance past a stop while the clock catches up.
void TravelClass::EstimateDistance(int *estMilesToNextLandmark, int *estMileMark)
{
    int milesTo;

    milesTo = Game::usergame->MilesToNextLandmark();
    if (milesTo < 0)
        milesTo = 0;

    // Scale today's mileage by the fraction of travel time used.
    *estMilesToNextLandmark = milesTo -
        Game::usergame->GetMilesToday() * travelTics / travelTicsPerDay;
    if (*estMilesToNextLandmark < 0)
        *estMilesToNextLandmark = 0;

    *estMileMark = Game::usergame->GetTotalMiles() + (milesTo - *estMilesToNextLandmark);
}
