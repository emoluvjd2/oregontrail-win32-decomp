#ifndef OTWIN_WELCOME_H
#define OTWIN_WELCOME_H

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "oregon.h"
#include <windows.h>
#include "dialog_audio_controls.h"

// WELCOME.CPP. Only the CD edition loads the Play and Stop buttons.
struct WelcomeDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};

typedef char WelcomeDlgInfoSizeCheck[sizeof(WelcomeDlgInfo) == 0x168 ? 1 : -1];

void InitWelcomeDlg(HWND hDlg);

#endif
