#ifndef OTWIN_WINDOW_RECT_H
#define OTWIN_WINDOW_RECT_H

#include <windows.h>

// OREGON.H. Win16 line records 307-322.
inline int CenterY(RECT& rect)
{
    return rect.top + (rect.bottom - rect.top) / 2;
}
inline int CenterX(RECT& rect)
{
    return rect.left + (rect.right - rect.left) / 2;
}
inline int Height(RECT& rect)
{
    return rect.bottom - rect.top;
}
inline int Width(RECT& rect)
{
    return rect.right - rect.left;
}

#endif
