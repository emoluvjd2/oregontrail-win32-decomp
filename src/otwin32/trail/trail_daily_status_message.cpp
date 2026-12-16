#include "usergame.h"
#include "../app/random.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Choose starting weather and precipitation for the departure month.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

const int january = 0, march = 2, april = 3, may = 4, june = 5, july = 6, august = 7;
const int clear = 0;

#include "game_month.inl"
