// Repaint the foreground after a change in wagon condition.
// At a stop the large landmark picture covers the wagon.
// On the trail an event can replace the normal wagon image.
// Between events, pass zero so the wagon condition selects the picture.
void TravelClass::DisplayOxBoxCondition(HWND hDlg)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (atLandmark) {
        landmarkDisplay->Display(hDlg, hDC);
    } else {
        landmarkDisplay->Hide();
        if (eventInProgress)
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, Events::currentevent.eventID);
        else
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, 0);
    }
    ReleaseDC(hDlg, hDC);
}
