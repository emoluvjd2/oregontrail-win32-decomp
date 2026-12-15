// TRAVEL.CPP, lines 1604-1660.
// Advance the current activity before charging time to the wagon.
// The trail clock ticks even while the wagon waits or crosses a river.
void TravelClass::Update(HWND hDlg)
{
    int estMilesToNextLandmark;
    int estMileMark;

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    if (atLandmark == 0 &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        travelTics < travelTicsPerDay) {
        CheckLocation(hDlg, &estMilesToNextLandmark);
    }

    if (atLandmark && wagonState != rivercrossing &&
        wagonState != setuprivercrossing && !CUserGame::usergame->GetWagonCondition() &&
        travelTics < travelTicsPerDay) {
        if (CLandmark::landmark->GetLandmarkID() != barlow_toll_road)
            ArrivedAtLandmark(hDlg);
    } else {
        if (wagonState == rivercrossing) {
            UpdateRiverCrossing(hDlg);
        } else {
            if ((CUserGame::usergame->GetWagonCondition() & resting) ||
                (CUserGame::usergame->GetWagonCondition() & delayed)) {
                UpdateWaitDay(hDlg);
            } else {
                if (timeOfDay < 2)
                    UpdateHalfDay(hDlg);
                else
                    UpdateHalfNight(hDlg);
            }
        }
    }

    if (OnTheTrail() != 0) {
        if (++travelTics >= travelTicsPerDay) {
            UpdateConditions(hDlg);
        }
    }

    ++trailTics;

    if (OnTheTrail() != 0 &&
        ticsPerMile > 0) {
        map->Update(hDlg, estMileMark);
    }
}
