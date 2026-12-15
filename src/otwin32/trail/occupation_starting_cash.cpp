#include "usergame.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "../constant.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "game_occupation.inl"

#pragma optimize("", on)
