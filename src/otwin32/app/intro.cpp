// INTRO.CPP
#define WIN32_LEAN_AND_MEAN
#include "main.h"
#include <windows.h>
#include "gendlg.h"
#include "oregon.h"
#include "window_rect.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "intro.inl"

typedef char IntroDlgInfoSize[sizeof(IntroDlgInfo) == 0xf0 ? 1 : -1];

#pragma optimize("", on)
