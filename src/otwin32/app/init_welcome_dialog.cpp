#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gendlg.h"
#include "welcome.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovery source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "welcome_init.inl"

#pragma optimize("", on)
