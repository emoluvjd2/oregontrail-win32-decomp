// TRAVEL.CPP, lines 1064-1079.
// Interpolate today's progress without changing the saved mileage.
// Stop both estimates at the next landmark.
void TravelClass::EstimateDistance(int *estMilesToNextLandmark, int *estMileMark)
{
    int milesTo = CUserGame::usergame->MilesToNextLandmark();
    if (milesTo < 0)
        milesTo = 0;
    *estMilesToNextLandmark = milesTo -
        CUserGame::usergame->GetMilesToday() * travelTics / travelTicsPerDay;
    if (*estMilesToNextLandmark < 0)
        *estMilesToNextLandmark = 0;
    *estMileMark = CUserGame::usergame->GetTotalMiles() + (milesTo - *estMilesToNextLandmark);
}
