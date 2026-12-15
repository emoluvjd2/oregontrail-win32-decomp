// TRAVEL.CPP, lines 212-283.
int TravelClass::Continue(HWND hDlg)
{
    int canContinue, estMilesToNextLandmark, estMileMark;

    // With a wave device open at a stop, the non-CD path closes MIDI twice.
    if (atLandmark && Playback::mci_playing) {
        CloseMCI();
        if (!Main::cdROMversion)
            CloseMidi();
    }
    if (!Main::cdROMversion)
        CloseMidi();

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);
    canContinue = CheckContinue(hDlg);

    if (atLandmark && (CUserGame::usergame->GetWagonCondition() & resting)) {
        RestAtLandmark(hDlg);
    } else {
        if (atLandmark && CLandmark::landmark->GetLandmarkType() == river &&
            !CUserGame::usergame->GetWagonCondition()) {
            InitRiverCrossing(hDlg);
        } else if (atLandmark && ContinueFromLandmark(hDlg) == 100) {
            return 100;
        }
    }

    if (!atLandmark && wagonState != rivercrossing && wagonState != setuprivercrossing)
        ContinueOnTrail(hDlg, canContinue, estMileMark);
    UpdateConditions(hDlg);
    return 0;
}

// TRAVEL.CPP, lines 289-318.
// Choose a branch at a fork. The Columbia River starts rafting and
// returns 100 so the caller skips the normal overland departure.
int TravelClass::ContinueFromLandmark(HWND hDlg)
{
    int which;
    if (CLandmark::landmark->GetNextLandmark(1) > 0)
        which = GetRoute(hDlg);
    else
        which = 0;

    if (CLandmark::landmark->GetNextLandmark(which) == columbia_river) {
        PostMessage(GetParent(hDlg), OTM_START_RAFTING, 0, 0L);
        return 100;
    }
    if (!(CUserGame::usergame->GetWagonCondition() & resting)) {
        CUserGame::usergame->UpdateLandmark(which);
        atLandmark = 0;
        map->SetPath();
        trottyOx->SetLandmark(Main::hSuppInst, CLandmark::landmark->GetLittleBmpID());
    }
    return 0;
}
