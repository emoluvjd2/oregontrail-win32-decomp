#ifndef OTWIN_GB_H
#define OTWIN_GB_H

// GB.CPP. Each dialog owns a raised and a depressed image for each button.
// Only the CD edition loads Play and Stop. DWL_USER holds the pointer
// belonging to this window, so the book and index keep separate bitmaps.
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

    static GuideIndexDlgInfo* FromWindow(HWND hDlg)
    {
        return (GuideIndexDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
    }
};

enum GuidePage {
    kGuideIndexDialog = 251,
    kGuidePageCount = 73,
    kGuideTitleBase = 2000,
    kGuideTextBase = 22100
};

#define kGuideBookPlay        306
#define kGuideBookStop        307
#define kGuideBookContents    310
#define kGuideBookPrevious    315
#define kGuideBookNext        316
#define kGuideBookBody        23000
#define kGuideBookIndexList   23001

enum GuidePageSize {
    kWaveNameLength = 21,
    kWaveSuffixLength = 5,
    kPageNumberLength = 3,
    kPageTitleLength = 30,
    kDialogTitleLength = 50
};

BOOL CALLBACK GuideDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
void InitGuideBookPage(HWND hDlg, int page);
BOOL CALLBACK GuideIndexDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

#endif
