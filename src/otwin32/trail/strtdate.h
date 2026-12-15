#ifndef OTWIN_STRTDATE_H
#define OTWIN_STRTDATE_H

#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"

// STRTDATE.CPP. The month controls and their artwork have separate ID ranges.
enum { kMarch = 0x582, kApril, kMay, kJune, kJuly, kAugust };

#define kMarchUp          0x283d
#define kMarchDown        0x283e
#define kAprilUp          0x283f
#define kAprilDown        0x2840
#define kMayUp            0x2841
#define kMayDown          0x2842
#define kJuneUp           0x2843
#define kJuneDown         0x2844
#define kJulyUp           0x2845
#define kJulyDown         0x2846
#define kAugustUp         0x2847
#define kAugustDown       0x2848

struct StartDateDlgInfo {
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj marchUp, marchDown;
    DIBObj aprilUp, aprilDown;
    DIBObj mayUp, mayDown;
    DIBObj juneUp, juneDown;
    DIBObj julyUp, julyDown;
    DIBObj augustUp, augustDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
};
typedef char StartDateSize[sizeof(StartDateDlgInfo) == 19 * sizeof(DIBObj) ? 1 : -1];

void InitStartDateDlg(HWND hDlg);

#endif
