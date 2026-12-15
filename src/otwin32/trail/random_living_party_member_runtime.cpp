#include "usergame.h"
// Choose a living traveler other than the leader, if possible.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

int random(int limit);
const int peoplemax = 5, dead = 15;

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

#include "game_victim.inl"

#pragma optimize("", on)
#pragma code_seg()
