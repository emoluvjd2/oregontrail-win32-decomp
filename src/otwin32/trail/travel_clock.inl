// TRAVEL.CPP, lines 1820-1836.
// Wait for the crossing interval to end before showing the result.
// Only a surviving party gets another event check and a fresh clock.
int TravelClass::UpdateRiverCrossing(HWND hDlg)
{
    if (trailTics % ticsPerRiverCrossing == 0) {
        Stop(hDlg);
        HandleRiverCrossingResults(hDlg);
        if (!CUserGame::usergame->PeopleCount()) {
            PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0L);
        } else {
            GenerateRandomEvents(hDlg, 0);
            travelTics = trailTics = 1;
        }
    }
    return 0;
}

// TRAVEL.CPP, lines 1844-1875.
void TravelClass::UpdateTicCounts()
{
    ticsPerWaitDay = 25;
    ticsPerRiverCrossing = 110;
    ticsPerHalfDay = Main::simSpeed * 500 / 50;
    if (timeOfDay <= 2)
        ticsPerHalfNight = Main::simSpeed * 9;
    else
        ticsPerHalfNight = Main::simSpeed * 3;

    if (CUserGame::usergame->GetPace() == steady) {
        travelTicsPerDay = ticsPerHalfDay * 2;
    } else {
        if (CUserGame::usergame->GetPace() == strenuous)
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight / 4;
        else
            travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight;
    }

    // At the start of a journey, use a twenty-mile day.
    if (CUserGame::usergame->GetMilesToday() == 0)
        ticsPerMile = travelTicsPerDay / 20;
    else
        ticsPerMile = travelTicsPerDay / CUserGame::usergame->GetMilesToday();
}
