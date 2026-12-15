// The non-CD splash screen adds the licensee from PRODUCT.PF.
// Paint the four edges of the frame in either edition.

void MainWindow::Paint()
{
    HDC hDC;

    tagPAINTSTRUCT ps;

    hDC = BeginPaint(hWnd, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    // The frame remains visible behind each of the child dialogs.
    frame1.Display(hDC, 0, 0);
    frame2.Display(hDC, 0, 0);
    frame3.Display(hDC, 0, 0);
    frame4.Display(hDC, 0, 0);

    if (showSplash) {
        splash->Display(hDC, 0, 0);
        if (!Main::cdROMversion)
            DisplayIdent(hDC);
        hTimer = SetTimer(hWnd, SPLASH_TIMER_ID, SPLASH_TIMEOUT, 0);
    }

    // The next repaint restarts the timer while the splash is visible.
    EndPaint(hWnd, &ps);
}
