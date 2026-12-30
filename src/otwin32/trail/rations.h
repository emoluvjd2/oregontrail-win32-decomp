#ifndef OTWIN_RATIONS_H
#define OTWIN_RATIONS_H

#include "../app/oregon.h"

#define kFilling      4055
#define kMeager       4056
#define kBare         4057
#define kFillingLabel 4657
#define kMeagerLabel  4659
#define kBareLabel    4661

struct RationsDlgInfo {
    int* which;
    DIBObj fillingUpDIB;
    DIBObj fillingDownDIB;
    DIBObj meagerUpDIB;
    DIBObj meagerDownDIB;
    DIBObj bareUpDIB;
    DIBObj bareDownDIB;
    DIBObj cancelUp;
    DIBObj cancelDown;

    static RationsDlgInfo* FromWindow(HWND hDlg) { return (RationsDlgInfo*)GetWindowLongA(hDlg, DWL_USER); }
};

#define kFillingUpDIB   4109
#define kFillingDownDIB 4110
#define kMeagerUpDIB    4112
#define kMeagerDownDIB  4113
#define kBareUpDIB      4115
#define kBareDownDIB    4116

#endif
