// TRAVEL.CPP, lines 469-486.
// Show the landmark scene at a stop. On the trail, give the ox display
// an event ID only while that event is in progress.
void TravelClass::DisplayOxBoxCondition(HWND hDlg)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (atLandmark)
        landmarkDisplay->Display(hDlg, hDC);
    else {
        landmarkDisplay->Hide();
        if (eventInProgress)
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, CurrentEvent::currentevent.eventID);
        else
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, 0);
    }
    ReleaseDC(hDlg, hDC);
}
