// OREGON.CPP. Win16 keeps the object pointer in the extra bytes
// reserved in MainWindow::Register. These helpers read and write
// the full far pointer at offset zero. The application supplies this
// address through the final argument to CreateWindow.
#ifdef OTWIN_GROUPED
#include "wndaccess.inl"
#endif

// The first WM_CREATE supplies the pointer in its CREATESTRUCT.
#include "window.h"
#include "usergame.h"
#include "app/playback_commands.h"
#include "app/midi_device.h"
#include "app/playback_status.h"
#include <string.h>

Window *GetPointer(HWND hWnd);
void SetPointer(HWND hWnd, Window *pWindow);
int far pascal find_prev_wnd(HWND wnd, long lParam);

#ifndef OTWIN_GROUPED
#include "app/main_audio.inl"
#endif
long far pascal WndProc(HWND hWnd, unsigned int iMessage, unsigned int wParam, long lParam)
{
    // Messages can arrive before Windows has attached the object.

    Window *pWindow = GetPointer(hWnd);

    if (!pWindow) {
        if (iMessage == WM_CREATE) {
            LPCREATESTRUCT lpcs;

            lpcs = (LPCREATESTRUCT)lParam;
            pWindow = (Window *)lpcs->lpCreateParams;

            SetPointer(hWnd, pWindow);
            return pWindow->LocalWndProc(iMessage, wParam, lParam);
        } else
            // Let Windows handle messages sent before WM_CREATE.
            return DefWindowProc(hWnd, iMessage, wParam, lParam);
    } else
        return pWindow->LocalWndProc(iMessage, wParam, lParam);

}

// A second copy looks for the top-level window owned by the previous
// instance. EnumWindows stops as soon as the callback returns FALSE.
// The callback cannot return the handle, so store it with its thunk.

// These two globals are recorded beside the callback in OREGON.CPP.
HWND prev_wnd;
WNDENUMPROC find_prev_wndi;

int far pascal find_prev_wnd(HWND wnd, long lParam)
{

    if (!GetParent(wnd) && GetWindowWord(wnd, GWW_HINSTANCE) == (HINSTANCE)lParam) {
        prev_wnd = wnd;
        return FALSE;
    }
    return TRUE;
}

// Windows passes the handle of an earlier instance only on Win16.
// If the user started the program twice, bring its active dialog
// to the front. Otherwise keep this instance running through the
// message loop until WM_QUIT.

// The application directory is needed for both help and CD playback.

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpszCmdLine, int nCmdShow)
{

    if (hPrevInstance) {
        find_prev_wndi = MakeProcInstance((FARPROC)find_prev_wnd, hInstance);
        EnumWindows(find_prev_wndi, (LPARAM)hPrevInstance);
        FreeProcInstance(find_prev_wndi);

        if (!prev_wnd)
            return 0;

        // A modal child may be in front of the main window.
        prev_wnd = GetLastActivePopup(prev_wnd);

        ShowWindow(prev_wnd, SW_SHOWNORMAL);
        SetActiveWindow(prev_wnd);
        return 0;
    }

    Main::hInstance = hInstance;
    Main::hPrevInstance = hPrevInstance;
    Main::nCmdShow = nCmdShow;

    GetModuleFileName(hInstance, Playback::exe_path, sizeof(Playback::exe_path));

    for (int i = strlen(Playback::exe_path); i > 0; --i) {
        if (Playback::exe_path[i] == '\\') {
            Playback::exe_path[i + 1] = '\0';
            break;
        }
    }

    // The automatic window object spans the message loop.
    // Its destructor runs before returning the exit status.
#if __BORLANDC__ == 0x410
    MainWindow MainWnd;

    return Main::MessageLoop();
#else
    // BC5 needs an explicit lifetime for the window to preserve the
    // message loop result across its destructor in the same stack slot.
    int result;
    {
        MainWindow MainWnd;
        result = Main::MessageLoop();
    }
    return result;
#endif
}

#ifndef OTWIN_GROUPED
#include "wndaccess.inl"
#endif
