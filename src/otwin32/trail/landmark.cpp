// LANDMARK.CPP (Win16 5:0000).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/main.h"
#include <string.h>
#include "landmark.h"
#include "../constant.h"
#include "usergame.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"

CLandmark* CLandmark::landmark = 0;

typedef char JournalChar;
enum { september = 8, november = 10, firstperson = 1 };

#pragma intrinsic(memcpy)
#pragma optimize("s", off)
#pragma optimize("t", on)

#include "landmark.inl"

#pragma optimize("", on)
