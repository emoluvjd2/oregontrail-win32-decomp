#ifndef OTWIN_APPLICATION_RUNTIME_LIFECYCLE_H
#define OTWIN_APPLICATION_RUNTIME_LIFECYCLE_H

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product header requires the 32-bit Microsoft compiler."
#endif

#include "../graphics/positioned_bitmap_descriptor_state.h"

#pragma pack(push, 1)

typedef int(__stdcall* DialogProc)(void* hDlg, unsigned int iMessage, unsigned int wParam, long lParam);

struct HuntResultsInfo;

// WM_TIMER ends the splash screen after four seconds.
#define kSplashTimer   700
#define kSplashTimeout 4000

// State values from the Win16 AppState debug record.
#define kNoState               0
#define kSplashState           1
#define kTitleState            2
#define kWelcomeState          3
#define kWhoAmIState           4
#define kStartDateState        5
#define kStoreState            6
#define kTravelState           7
#define kHuntState             8
#define kRaftState             9
#define kEditState             10
#define kWillametteValleyState 11
#define kScoreState            12
#define kDeathState            13

class Window {
public:
    void* hWnd;
    int Show(int nCmdShow);
    virtual long LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam) = 0;
};

class MainWindow : public Window {
    static char szClassName[14];
    static int registered;
    static int firstShop;

public:
    virtual long LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam);

    int appState;
    DialogProc nonModalDlgProcInst;
    void* hEditBox;
    DIBObj frame1;
    DIBObj frame2;
    DIBObj frame3;
    DIBObj frame4;
    DIBObj* splash;
    unsigned int hTimer;
    int showSplash;

    int CheckGameSave();
    int CheckLogSave();
    int CheckScore() const;
    void CleanupChildren();
    void Paint();

    int ProcessEditMenu(unsigned int menuItem, unsigned int lParam);
    int ProcessFileMenu(unsigned int menuItem, long lParam);
    int ProcessGameMenu(unsigned int menuItem, long lParam);
    int ProcessHelpMenu(unsigned int menuItem, long lParam);
    static void Register();
    void SetMenus(void* hMenu);
    void SetupFonts();
    void SetupGameConfig();
    void ToggleItem(int itemID, int insLoc);
    void ToggleMusic();
    void ToggleSound();
    long CallHelp();

    void CheckVideoMode();
    int InitPalette();
    void LoadSplash();
    void LoadFrame();

    void BuildHuntResultsMsg(HuntResultsInfo* outcome);
    void CreateMainWindow();
    void CreateBrushes();
    MainWindow();
    ~MainWindow();
};

#pragma pack(pop)

#endif
