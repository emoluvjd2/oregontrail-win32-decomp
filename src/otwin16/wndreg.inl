// OREGON.CPP, lines 1826-1846.
long far pascal WndProc(HWND, unsigned int, unsigned int, long);
// Reserve room in each window for the object pointer used by WndProc.
void MainWindow::Register()
{
    WNDCLASS wndclass;

    wndclass.style = CS_BYTEALIGNWINDOW;
    wndclass.lpfnWndProc = WndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = sizeof(Window *);
    wndclass.hInstance = Main::hInstance;
    if (Main::cdROMversion)
        wndclass.hIcon = LoadIcon(Main::hInstance, MAKEINTRESOURCE(OTCD_ICON));
    else
        wndclass.hIcon = LoadIcon(Main::hInstance, MAKEINTRESOURCE(OTWIN_ICON));
    wndclass.hCursor = LoadCursor(0, IDC_ARROW);
    wndclass.hbrBackground = 0;
    wndclass.lpszMenuName = "MAINMENU";
    wndclass.lpszClassName = szClassName;

    if (!RegisterClass(&wndclass))
        FatalAppExit(0, OT_TEXT_WINDOW_CLASS);
}
