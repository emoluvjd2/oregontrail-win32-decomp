#ifndef OTWIN_RATIONS_H
#define OTWIN_RATIONS_H

#include "../app/oregon.h"

enum {
    kFilling = 0xfd7,
    kMeager = 0xfd8,
    kBare = 0xfd9,
    kFillingLabel = 0x1231,
    kMeagerLabel = 0x1233,
    kBareLabel = 0x1235
};

struct RationsDlgInfo {
    int *which;
    DIBObj fillingUpDIB;
    DIBObj fillingDownDIB;
    DIBObj meagerUpDIB;
    DIBObj meagerDownDIB;
    DIBObj bareUpDIB;
    DIBObj bareDownDIB;
    DIBObj cancelUp;
    DIBObj cancelDown;
};

typedef char RationsDlgInfoSizeCheck[sizeof(RationsDlgInfo) == 0x144 ? 1 : -1];

enum {
    kFillingUpDIB = 0x100d,
    kFillingDownDIB = 0x100e,
    kMeagerUpDIB = 0x1010,
    kMeagerDownDIB = 0x1011,
    kBareUpDIB = 0x1013,
    kBareDownDIB = 0x1014
};

#endif
