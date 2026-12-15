#ifndef OTWIN16_TITLE_H
#define OTWIN16_TITLE_H

#include "otctrl.h"
#include "legends.h"

// TITLE.H. A timer tick lasts thirty seconds. InitTitleDlg starts
// with two ticks. On subsequent changes Toggle gives the title two
// ticks and the List of Legends one. When the list is disabled,
// Toggle leaves the title on screen.
//
// The dialog stops its timer while the application is inactive.
// hTimer holds the value returned by SetTimer for use by KillTimer.

const int TITLE_TIMER_ID = 1000;
const int TITLE_TIMEOUT = 30000;

// Both views use the same dialog and keep their bitmaps until it closes.
struct TitleDlgInfo {
    DIBObj titleDIB, legendDIB;
    DIBObj loadBtnUp, loadBtnDown, travelBtnUp, travelBtnDown;
    LegendList legendList;
    int hTimer, toggleCnt;
    RaisedPanel panel;
};
typedef char TitleInfoSize[sizeof(TitleDlgInfo) == 492 ? 1 : -1];

#endif
