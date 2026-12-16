#ifndef OTWIN_WHOAMI_H
#define OTWIN_WHOAMI_H

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "oregon.h"
#include "../graphics/dialog_bitmap_ids.h"

// WHOAMI.CPP. The eight occupation buttons and five name fields form
// two contiguous ranges of controls. Each occupation also has a string
// resource at the same offset from kFirstOccupationString.
enum {
    kFirstOccupationString = 160,
    kExplainDialog = 223,
    kExplainUp = 10248,
    kExplainDown = 10249,
    kWhoAmIBackdrop = 1305,

    kInfo = 305,
    kFirstLabel = 1300,
    kLastLabel = 1303,
    kFirstOccupation = 1311,
    kLastOccupation = 1318,
    kLeaderName = 1320,
    kPartyName2 = 1321,
    kPartyName3 = 1322,
    kPartyName4 = 1323,
    kPartyName5 = 1324
};

struct WhoAmIDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};

#include <windows.h>

BOOL CALLBACK WhoAmIExplainDlgProc(HWND, UINT, WPARAM, LPARAM);
void InitWhoAmIDlg(HWND hDlg);
void PaintWhoAmIDlg(HWND hDlg);
void GetWhoAmIInfo(HWND hDlg);

#endif
