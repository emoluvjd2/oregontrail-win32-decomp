#ifndef OTWIN_GB_H
#define OTWIN_GB_H

// GB.CPP. Each dialog owns a raised and a depressed image for each button.
// Each build supplies DIBObj with its own handle and coordinate widths.
struct GuideDlgInfo {
    DIBObj prevUp;
    DIBObj prevDown;
    DIBObj nextUp;
    DIBObj nextDown;
    DIBObj indexUp;
    DIBObj indexDown;
    DIBObj playUp;
    DIBObj playDown;
    DIBObj stopUp;
    DIBObj stopDown;
    DIBObj okUp;
    DIBObj okDown;

    static GuideDlgInfo* FromWindow(HWND hDlg)
    {
        return (GuideDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
    }
};

struct GuideIndexDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj cancelUp;
    DIBObj cancelDown;
};

enum GuidePage {
    kGuideIndexDialog = 0xfb,
    kGuidePageCount = 73,
    kGuideTitleBase = 2000,
    kGuideTextBase = 0x5654
};

#define kGuideBookContents 310
#define kGuideBookPrevious 315
#define kGuideBookNext 316
#define kGuideBookBody 23000
#define kGuideBookIndexList 23001

enum GuideMessage {
    kMenuClose = 0x466
};

enum GuidePageSize {
    kWaveNameLength = 21,
    kWaveSuffixLength = 5,
    kPageNumberLength = 3,
    kPageTitleLength = 30,
    kDialogTitleLength = 50
};

#endif
