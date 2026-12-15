#ifndef OTWIN_WHOAMI_H
#define OTWIN_WHOAMI_H

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "oregon.h"
#include <stddef.h>

// WHOAMI.CPP. The eight occupation buttons and five name fields form
// two contiguous ranges of controls.
enum {
    kInfo = 0x131,
    kFirstOccupation = 0x51f,
    kLastOccupation = 0x526,
    kLeaderName = 0x528,
    kPartyName2 = 0x529,
    kPartyName3 = 0x52a,
    kPartyName4 = 0x52b,
    kPartyName5 = 0x52c
};

struct WhoAmIDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};
typedef char WhoAmIStateSizeCheck[sizeof(WhoAmIDlgInfo) == 0x118 ? 1 : -1];
typedef char WhoAmIBitmapSizeCheck[sizeof(DIBObj) == 0x28 ? 1 : -1];
typedef char WhoAmIInfoUpOffsetCheck[offsetof(WhoAmIDlgInfo, explainUp) == 0x0 ? 1 : -1];
typedef char WhoAmIInfoDownOffsetCheck[offsetof(WhoAmIDlgInfo, explainDown) == 0x28 ? 1 : -1];
typedef char WhoAmIContinueUpOffsetCheck[offsetof(WhoAmIDlgInfo, okUp) == 0x50 ? 1 : -1];
typedef char WhoAmIContinueDownOffsetCheck[offsetof(WhoAmIDlgInfo, okDown) == 0x78 ? 1 : -1];
typedef char WhoAmIBackUpOffsetCheck[offsetof(WhoAmIDlgInfo, cancelUp) == 0xa0 ? 1 : -1];
typedef char WhoAmIBackDownOffsetCheck[offsetof(WhoAmIDlgInfo, cancelDown) == 0xc8 ? 1 : -1];
typedef char WhoAmIBackdropOffsetCheck[offsetof(WhoAmIDlgInfo, backDIB) == 0xf0 ? 1 : -1];

#include <windows.h>

void InitWhoAmIDlg(HWND hDlg);
void PaintWhoAmIDlg(HWND hDlg);
void GetWhoAmIInfo(HWND hDlg);

#endif
