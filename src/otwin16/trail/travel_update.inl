// Process one tick of the running simulation.
//
// Three counters have different roles.
//
//     tics         Timer messages, including time spent stopped.
//     trailTics    Progress through the current phase or wait.
//     travelTics   Distance covered in the current travel day.
//
// Estimate the position before changing phases. A transition into
// night can leave the scene animated while the remaining travel
// time has already run out.
void TravelClass::Update(HWND hDlg)
{
    int estMilesToNextLandmark;
    int estMileMark;

    UpdateTicCounts();

    // Use the current settings, which may have changed in a dialog.
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    // During a crossing the river animation owns the route transition.
    if (atLandmark == 0 &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        travelTics < travelTicsPerDay) {
        CheckLocation(hDlg, &estMilesToNextLandmark);
    }

    // CheckLocation may have set atLandmark. The Barlow road
    // posts an arrival directly to the valley window, bypassing
    // the usual landmark display.
    if (atLandmark &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        !Game::usergame->GetWagonCondition() &&
        travelTics < travelTicsPerDay) {

        if (Route::landmark->GetLandmarkID() != barlow_toll_road)
            ArrivedAtLandmark(hDlg);

        // The next timer message will see the stopped state.
    } else {

        if (wagonState == rivercrossing) {
            UpdateRiverCrossing(hDlg);
        } else {
#if __BORLANDC__ >= 0x500
            if ((Game::usergame->GetWagonCondition() & resting) ||
                (Game::usergame->GetWagonCondition() & delayed)) {
                UpdateWaitDay(hDlg);
            } else {
                if (timeOfDay < 2)
                    UpdateHalfDay(hDlg);
                else
                    UpdateHalfNight(hDlg);
            }
#else
            if ((Game::usergame->GetWagonCondition() & resting) || (Game::usergame->GetWagonCondition() & delayed)) {
                UpdateWaitDay(hDlg);
            } else if (timeOfDay < 2)
                UpdateHalfDay(hDlg);
            else
                // Sunset and night use the shorter timer.
                UpdateHalfNight(hDlg);
#endif
        }
    }

    if (OnTheTrail() != 0) {
        if (++travelTics >= travelTicsPerDay)
            // The wagon has reached its camping time.
            UpdateConditions(hDlg);
    }
    ++trailTics;

    // A phase change can have stopped travel since the first test.
    if (OnTheTrail() != 0 && ticsPerMile > 0)
        map->Update(hDlg, estMileMark);
}
