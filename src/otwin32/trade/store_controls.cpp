// STORE.CPP. Field layout and purchase totals.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "../app/main.h"
#include "../app/gendlg.h"
#include "store_prices.h"
#include "store.h"

#pragma intrinsic(memset, strlen)
#pragma comment(lib, "user32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "store_controls.inl"

#pragma optimize("", on)
