#ifndef OTWIN_TITLE_H
#define OTWIN_TITLE_H

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/otctrl.h"

#include "legends.h"

#pragma pack(push, 1)
struct TitleDlgInfo {
    DIBObj titleDIB;
    DIBObj legendDIB;
    DIBObj loadBtnUp;
    DIBObj loadBtnDown;
    DIBObj travelBtnUp;
    DIBObj travelBtnDown;
    LegendList legendList;
    unsigned int hTimer;
    unsigned int toggleCnt;
    RaisedPanel panel;
};
#pragma pack(pop)

typedef char TitleDlgInfoSizeCheck[
    sizeof(TitleDlgInfo) == 0x242 ? 1 : -1];

enum {
    kTitleLoad = 0x3e9,
    kTitleNew = 0x3ea,
    kLegendHeading = 0x3f2,
    kScoreHeading = 0x3f3,
    kLegendNameFirst = 0x3fc,
    kLegendRankFirst = 0x406,
    kLegendScoreFirst = 0x410,
    kTitleTimer = 1000,
    kTitleIdleInterval = 30000
};

int BuildListOfLegends(HWND hDlg, TitleDlgInfo* dlgInfo);
void InitTitleDlg(HWND hDlg, TitleDlgInfo* dlgInfo);
void PaintTitleDlg(HWND hDlg, TitleDlgInfo* dlgInfo);
void Toggle(HWND hDlg, TitleDlgInfo* dlgInfo);

#endif
