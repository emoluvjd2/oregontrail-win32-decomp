#ifndef OTWIN_MAIN_H
#define OTWIN_MAIN_H

// OREGON.CPP. The application shares these settings and handles with its
// dialogs. The handles are opaque pointers in the original Win32 ABI.
class Main {
public:
    static void* hInstance;
    static void* hSuppInst;
    static void* hPrevInstance;
    static void* hAccelerators;
    static int nCmdShow;
    static void* hPal;
    static void* hBackBrush;
    static void* hEditBrush;
    static void* hNonModalDlg;
    static void* hNonModalChild1;
    static void* hNonModalChild2;
    static void* hFont;
    static void* hSmallFont;
    static const char* iniFileName;
    static int simSpeed;
    static int huntTime;
    static int soundOn;
    static int musicOn;
    static int enableLegends;
    static int enableEpitaphs;
    static int newGameData;
    static int newLogData;
    static int working;
    static char* helpFilePath;  // Win95 only. Name inferred from WinHelp calls.
    static int cdROMversion;
    static int MessageLoop();
};

#endif
