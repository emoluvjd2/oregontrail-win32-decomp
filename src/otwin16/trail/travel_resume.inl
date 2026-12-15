// Test whether mileage can advance on this tick. A party can
// spend time at a landmark, resting or in the river without
// making any progress on the map.
#if __BORLANDC__ >= 0x500
// Disable BC5 optimization to preserve the separate return paths.
#pragma option -Od
#endif
int TravelClass::OnTheTrail()
{
    if (atLandmark == 0 &&
        Game::usergame->GetWagonCondition() == 0 &&
        wagonState != rivercrossing &&
        simState != simstopped &&  // A suspended trip still counts.
        travelTics < travelTicsPerDay)
        return 1;
    else
        return 0;
}

// At a landmark the wagon remains out of view. Restart the clock
// to count down the rest days and enable the appropriate buttons.

int TravelClass::RestAtLandmark(HWND hDlg)
{

    simState = simmoving;
    SetButtons(hDlg, 1);
    return 0;
}

// Restore the landmark tune when a dialog closes. The wagon must
// be ready to travel and the selected MCI or MIDI device idle.
// The caller handles restarting travel separately.
void TravelClass::Resume(HWND hDlg)
{

    if (atLandmark && Main::musicOn && simState != simmoving) {
        if (!Game::usergame->GetWagonCondition()) {
            if ((Main::cdROMversion && !PlaybackStatus::mci_playing) ||
                (!Main::cdROMversion && !MidiDevice::midi_playing))
                landmarkDisplay->PlayTune(hDlg);
        }
    }
}
