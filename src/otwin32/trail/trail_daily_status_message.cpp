#include "usergame.h"
#include "../app/random.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Choose starting weather and precipitation for the departure month.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovered runtime requires 32-bit MSVC."
#endif

#pragma comment(lib, "kernel32.lib")

#pragma code_seg(".text")
const int january = 0, march = 2, april = 3, may = 4, june = 5, july = 6, august = 7;
const int clear = 0;

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "game_month.inl"

#pragma optimize("", on)
#pragma code_seg()
