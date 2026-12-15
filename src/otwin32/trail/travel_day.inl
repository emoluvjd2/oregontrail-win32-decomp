// TRAVEL.CPP, lines 1781-1793.
// Check for events and restart the half-day timer at midday.
// Both midday and sunset refresh the condition display.
int TravelClass::UpdateHalfDay(HWND hDlg)
{
    if (trailTics % ticsPerHalfDay == 0) {
        ++timeOfDay;
        if (timeOfDay == 1) {
            GenerateRandomEvents(hDlg, timeOfDay);
            trailTics = 1;
        }
        UpdateConditions(hDlg);
    }
    return 0;
}
