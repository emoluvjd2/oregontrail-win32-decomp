#include "simtime.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma intrinsic(strcat)

#pragma optimize("s", off)
#pragma optimize("t", on)

// VC4 uses the underscored CRT entry point.
#define itoa _itoa
#include "calendar_format.inl"
#undef itoa

#pragma optimize("", on)
