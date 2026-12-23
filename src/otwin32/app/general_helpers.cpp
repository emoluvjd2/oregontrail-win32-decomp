#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gendlg.h"
#include "main.h"
// Busy cursor selection for dialog transitions.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This file needs the 32-bit Microsoft C++ compiler."
#endif

// 0040d530
//
// Selects the busy cursor during state transitions, otherwise restores the
// dialog class cursor and reports whether a valid cursor was available.
int SelectDialogCursor(
    int force_busy_cursor,
    void* window)
{
    if (force_busy_cursor != 0) {
        SetCursor(
            LoadCursor(NULL, IDC_WAIT));
        return 1;
    }

    long cursor = GetClassLongA(window, -12);
    if (cursor != 0) {
        SetCursor((HCURSOR)cursor);
    }

    return static_cast<unsigned long>(cursor) >= 1;
}
