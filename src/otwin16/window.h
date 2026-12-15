#ifndef OTWIN16_WINDOW_H
#define OTWIN16_WINDOW_H
#include "otctrl.h"
#include "app/app_state.h"
#include "app/splash.h"
void DisplayIdent(HDC hDC);
struct HuntResultsInfo;

class MainWindow : public Window {
    static signed char szClassName[14];
    static int registered;
    AppState appState;

    // The nonmodal dialog belongs to the current game screen.
    FARPROC nonModalDlgProcInst;
    HWND hEditBox;

    // Four strips surround the playfield. The splash is temporary.
    DIBObj frame1, frame2, frame3, frame4;
    DIBObj *splash;
    int hTimer, showSplash;

public:
    void CallHelp();
    int CheckGameSave();
    int CheckLogSave();
    int CheckScore();
    void CheckVideoMode();
    void CleanupChildren();
    void CreateMainWindow();
    void CreateBrushes();
    int InitPalette();
    void LoadFrame();
    void LoadSplash();
    virtual long LocalWndProc(unsigned int, unsigned int, long);
    void BuildHuntResultsMsg(HuntResultsInfo *hr);
    void Paint();

    long ProcessEditMenu(unsigned int menuItem, long lParam);
    long ProcessFileMenu(unsigned int menuItem, long lParam);
    long ProcessGameMenu(unsigned int menuItem, long lParam);
    long ProcessHelpMenu(unsigned int menuItem, long lParam);
    void SetMenus(HMENU hMenu);

    void SetupFonts();
    void SetupGameConfig();
    void ToggleItem(int itemID, int insLoc);
    void ToggleMusic();
    void ToggleSound();
    static void Register();
    MainWindow();
    ~MainWindow();
};
typedef char MainWindowSize[sizeof(MainWindow) == 132 ? 1 : -1];

#endif
