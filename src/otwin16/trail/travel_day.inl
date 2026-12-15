// Advance at the midpoint of the day and again at sunset.
//
// Only the midday transition generates events here. After that
// transition reset the phase counter so the afternoon gets a full
// half day of its own.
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
