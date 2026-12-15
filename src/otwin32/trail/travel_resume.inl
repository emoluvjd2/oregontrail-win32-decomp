// TRAVEL.CPP, lines 1421-1431.
// Count travel time only between stops, with a clear wagon condition
// and time left in the day's journey.
int TravelClass::OnTheTrail()
{
    if (atLandmark == 0 &&
        CUserGame::usergame->GetWagonCondition() == 0 &&
        wagonState != rivercrossing &&
        simState != simstopped &&
        travelTics < travelTicsPerDay)
        return 1;
    else
        return 0;
}

// Win95 defines RestAtLandmark in utility_stubs.cpp.

// TRAVEL.CPP, lines 1447-1457.
void TravelClass::Resume(HWND hDlg)
{
    if (atLandmark && Main::musicOn && simState != simmoving &&
        !CUserGame::usergame->GetWagonCondition()) {
        if ((Main::cdROMversion && !Playback::mci_playing) ||
            (!Main::cdROMversion && !Playback::midi_playing))
            landmarkDisplay->PlayTune(hDlg);
    }
}
