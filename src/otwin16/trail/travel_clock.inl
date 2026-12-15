// At the end of the animation apply the result before checking
// for survivors. Only a surviving party can receive a new event.
// A party with no survivors returns to the main window for the death dialog.
int TravelClass::UpdateRiverCrossing(HWND hDlg)
{

    if (trailTics % ticsPerRiverCrossing == 0) {
        Stop(hDlg);
        HandleRiverCrossingResults(hDlg);

        if (!Game::usergame->PeopleCount()) {
            PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0L);
        } else {

            GenerateRandomEvents(hDlg, 0);
            travelTics = trailTics = 1;
        }
    }
    return 0;
}

// Convert simulation speed and pace into timer intervals.
//
// Waiting days and river animations have fixed durations. For
// ordinary travel, the speed setting scales the daylight period
// and the two night phases. Pace determines how much of the
// first night phase the party can use for travel.
void TravelClass::UpdateTicCounts()
{

    ticsPerWaitDay = 25;
    ticsPerRiverCrossing = 110;

    // Each WM_TIMER interval represents 50 milliseconds.
    ticsPerHalfDay = Main::simSpeed * 500 / 50;

    // The sunset transition lasts three times as long as the
    // second half of the night. Update recalculates this interval
    // on each tick, including the first tick of a new phase.
    if (timeOfDay <= 2)
        ticsPerHalfNight = Main::simSpeed * 9;
    else
        ticsPerHalfNight = Main::simSpeed * 3;

    // A steady party stops at sunset. Faster parties travel later.
#if __BORLANDC__ >= 0x500
    if (Game::usergame->GetPace() == steady) {
        travelTicsPerDay = ticsPerHalfDay * 2;
    } else {
        if (Game::usergame->GetPace() == strenuous)
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight / 4;
        else
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight;
    }
#else
    if (Game::usergame->GetPace() == steady)
        // Use both daylight intervals and none of the night.
        travelTicsPerDay = ticsPerHalfDay * 2;
    else if (Game::usergame->GetPace() == strenuous)
        travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight / 4;
    else
        travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight;
#endif

    // At the start of a journey, use a twenty-mile day.
    if (Game::usergame->GetMilesToday() == 0)
        ticsPerMile = travelTicsPerDay / 20;
    else
        ticsPerMile = travelTicsPerDay / Game::usergame->GetMilesToday();
}
