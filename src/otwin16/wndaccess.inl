#include "module.h"
#ifndef OTWIN_GROUPED
// USERGAME.H
OTWIN_MODULE_INLINE void CUserGame::SetLastHunt(short miles) { LastHunt = miles; }

// Window::Show has the same definition on both Windows targets.
OTWIN_MODULE_INLINE
#include "app/window_show.inl"
#endif

// OREGON.CPP, lines 2249-2256.
// Use the same slot when associating the window and forwarding messages.
OTWIN_MODULE_INLINE Window *GetPointer(HWND hWnd)
{
    return (Window *)GetWindowLong(hWnd, 0);
}
OTWIN_MODULE_INLINE void SetPointer(HWND hWnd, Window *pWindow)
{
    SetWindowLong(hWnd, 0, (long)pWindow);
}
