#include "oregon.h"

// OREGON.H, lines 307-315.
int CenterX(tagRECT &rect) { return rect.left + (rect.right - rect.left) / 2; }
int CenterY(tagRECT &rect) { return rect.top + (rect.bottom - rect.top) / 2; }
int Width(tagRECT &rect) { return rect.right - rect.left; }
int Height(tagRECT &rect) { return rect.bottom - rect.top; }
