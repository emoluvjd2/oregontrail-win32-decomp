#include "usergame.h"
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "calendar_start.inl"

#include "game_arrival.inl"

#pragma optimize("", on)
