#ifndef OTWIN_GB_H
#define OTWIN_GB_H
struct GuideIndexDlgInfo {
    DIBObj okUp, okDown;
    DIBObj cancelUp, cancelDown;
};
typedef char GuideIndexDlgSize[sizeof(GuideIndexDlgInfo) == 112 ? 1 : -1];

// Each button has a raised image and a pressed image. Only the CD
// version loads the images for the Play and Stop controls.
struct GuideDlgInfo {
    DIBObj prevUp, prevDown;
    DIBObj nextUp, nextDown;
    DIBObj indexUp, indexDown;
    DIBObj playUp, playDown;
    DIBObj stopUp, stopDown;
    DIBObj okUp, okDown;
};
typedef char GuideDlgSize[sizeof(GuideDlgInfo) == 336 ? 1 : -1];

enum {
    kGuideIndexDialog = 0xfb, kGuidePageCount = 73, kMenuClose = 0x466,
    kGuideTitleBase = 2000, kGuideTextBase = 0x5654,
    kGuideBookContents = 310, kGuideBookPrevious = 315, kGuideBookNext = 316,
    kGuideBookBody = 23000, kGuideBookIndexList = 23001,
    kWaveNameLength = 21, kWaveSuffixLength = 5, kPageNumberLength = 3,
    kPageTitleLength = 30, kDialogTitleLength = 50
};
#endif
