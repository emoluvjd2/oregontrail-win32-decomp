// Start or resume the trip from the current view.
//
// A return of 100 tells the caller that the rafting window is
// taking over. Other paths return zero, including a failed attempt
// to continue. The simulation state records whether time advances.

int TravelClass::Continue(HWND hDlg)
{

    // Two distances serve different views. The remaining miles
    // position the next stop in the wagon view. The mile marker
    // is the total distance along the route, including the part
    // of the current day already traveled.

    int canContinue;

    int estMilesToNextLandmark;
    int estMileMark;

    // The non-CD path can reach CloseMidi twice when a wave
    // device was still active at the landmark.
    if (atLandmark && PlaybackStatus::mci_playing) {
        CloseMCI();
        if (!Main::cdROMversion)
            CloseMidi();
    }
    if (!Main::cdROMversion)
        CloseMidi();

    // Changes to pace or simulation speed take effect here.
    UpdateTicCounts();

    // Read both distances before a route choice changes the destination.
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    // Check the party and wagon even if the next action is a rest.
    canContinue = CheckContinue(hDlg);

    if (atLandmark && (Game::usergame->GetWagonCondition() & resting)) {
        RestAtLandmark(hDlg);

    } else {

        if (atLandmark && Route::landmark->GetLandmarkType() == river && !Game::usergame->GetWagonCondition()) {
            InitRiverCrossing(hDlg);

        } else if (atLandmark) {
            if (ContinueFromLandmark(hDlg) == 100)
                return 100;
        }
    }

    // The calls above can change both atLandmark and wagonState.
    //
    //     Current action        What happens to the travel view
    //     Rest at a stop        The landmark remains visible.
    //     Take the raft         Control has already returned above.
    //     Cancel a crossing     The party remains at the river.
    //     Begin a crossing      The crossing animation owns the view.
    //     Choose a route       The new landmark approaches as the
    //                          wagon travels toward it.
    //
    // During setup a crossing dialog can dispatch messages of its
    // own. Check both crossing states here before redrawing the
    // ordinary map and wagon.
    //
    // ContinueOnTrail also handles a party that cannot move. It
    // draws the trail first, then calls Stop to reset the controls.
    if (!atLandmark &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing)
        ContinueOnTrail(hDlg, canContinue, estMileMark);

    // Refresh the status fields even when the party stayed put.
    UpdateConditions(hDlg);

    return 0;
}

// Choose a route before advancing the next landmark. The Columbia
// River uses a separate rafting window. It leaves the travel dialog
// through a posted message and the special return value 100.

int TravelClass::ContinueFromLandmark(HWND hDlg)
{
    int which;

    // A second destination marks a fork. At other stops the
    // only valid choice is route zero.
    if (Route::landmark->GetNextLandmark(1) > 0) {
        which = GetRoute(hDlg);
    } else {
        which = 0;
    }

    // The parent opens the rafting window on the next message.
    if (Route::landmark->GetNextLandmark(which) == columbia_river) {

        PostMessage(GetParent(hDlg), OTM_START_RAFTING, 0, 0L);
        return 100;
    }

    // Resting keeps the current stop. On departure the visited
    // landmarks determine which path the map will draw.
    if (!(Game::usergame->GetWagonCondition() & resting)) {
        Game::usergame->UpdateLandmark(which);
        atLandmark = 0;
        map->SetPath();
        trottyOx->SetLandmark(Main::hSuppInst, Route::landmark->GetLittleBmpID());
    }

    return 0;
}
