// Create the main window and dispatch commands to the active screen.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>

// The main window owns the wave and MIDI command blocks.
// Keep them alive while Windows plays a recording.
// The completion message can arrive after the initiating dialog closes.

#include "usergame.h"
#include "constant.h"
#include "landmark.h"
#include "usermsg.h"

// The top-level dialogs share a single message loop.
//
// The state number identifies the dialog that was active before this one.
// The title dialog skips the opening animation after the score screen.
enum AppState {
    no_state, splash_state, title_state, welcome_state, whoami_state, startdate_state,
    store_state, travel_state, hunt_state, raft_state, edit_state, willvall_state,
    score_state, death_state
};

#include "oregon.h"
#include "otctrl.h"
#include "animate.h"
#include "legends.h"
#include "title.h"
#include "welcome.h"
#include "log.h"
#include "trvbox.h"
#include "hunting.h"
#include "rafting.h"
#include "river.h"
#include "travel.h"
// OREGON.CPP. Preferences, hunt results, save prompt and message loop.

// The application starts with the splash screen. A timer dismisses it
// so that the player can continue even without pressing a key.
//
// MainWindow owns the menu and the dialog for the current screen.
// When it changes screens, the old dialog must stop receiving messages.
// The player can still return to the title after viewing the score.
//
// Keep the timer number separate from the duration. Windows sends
// the number back in wParam when the interval in milliseconds expires.

// The first paint of the splash screen starts the four-second timer.
const int SPLASH_TIMER_ID = 700;
const int SPLASH_TIMEOUT = 4000;

// DisplayIdent uses the product information when drawing the screen.
//
// The identification record uses fixed fields for the product and owner.

struct ident_struct {
    long product_number;
    int ident_flag, demo_flag, write_flag;
    int server_flag, server_stat;
    int run_count, misc_flag, major_version, minor_version;
    char copyright[41];
    char mecc_addr1[41], mecc_addr2[41];
    char mecc_phone[41];
    char ident_string[41];
    char member_number[41];
    char user_name[41], product_name[41];
};

#include "midi.h"

// DisplayIdent paints the registered owner's name on the main window.
void DisplayIdent(HDC hDC);

// The main window owns the display settings and playback state.
// The travel dialog compares the device ID in a completion notice
// with the one returned by the MIDI open command.

// The CD declares cyChar before firstShop. No use has been recovered.
int cyChar;
static int firstShop;   // LocalWndProc uses this on the first visit to the store.
int video_256;
// OREGON.CPP. Audio state follows the application path in DGROUP.
char exe_path[80];

// OpenMCI tries the .s file and then the .m file beside the application.
// Each attempt starts with a fresh copy of the directory.

// Wave and MIDI operations keep separate MCI parameter blocks.
// Each block stays valid after a command has been sent.
tagMCI_GENERIC_PARMS mci_gen;
tagMCI_PLAY_PARMS mci_play;
tagMCI_STATUS_PARMS mci_status;
tagMCI_WAVE_OPEN_PARMS mci_open;
tagMCI_GENERIC_PARMS midi_gen;
tagMCI_PLAY_PARMS midi_play;
tagMCI_STATUS_PARMS midi_status;
tagMCI_OPEN_PARMS midi_open;

int midi_playing;
int midi_available;
int mci_playing;

// The main window reports the supplies used on a hunt.
// HuntResultsDlgProc reads this summary when its dialog opens.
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
// MainWindow occupies 132 bytes in the Win16 build.

// Session lifetime
//
// The main window creates the game data before entering the message
// loop and releases it in its destructor. The state survives a change
// of screen, so the travel and hunting dialogs can both update the
// same food supply and party record.
// Starting another trip resets that record in CUserGame::NewGame.

// SimSpeedDlgProc offers three speeds. A value read from the
// configuration file can fall between two of those choices.
//
//     8 or more      select 8
//     4 through 7    select 4
//     less than 4    select 2
//
// OK writes the selected speed in decimal and returns that speed
// to the caller. Cancel returns zero and leaves the profile alone.
int far pascal SimSpeedDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int curSimSpeed;
    signed char numStr[2];
    RECT dlgRect, parentRect;
    POINT centerPt;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Center the dialog over the parent window.
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);

        curSimSpeed = Main::simSpeed;
        if (curSimSpeed >= 8)
            CheckDlgButton(hDlg, RBTN_SIMSPEED_8, TRUE);
        else if (curSimSpeed >= 4)
            CheckDlgButton(hDlg, RBTN_SIMSPEED_4, TRUE);
        else
            CheckDlgButton(hDlg, RBTN_SIMSPEED_2, TRUE);
        return FALSE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            // The slowest setting is the fallback when neither faster speed is checked.
            if (IsDlgButtonChecked(hDlg, RBTN_SIMSPEED_8))
                curSimSpeed = 8;
            else if (IsDlgButtonChecked(hDlg, RBTN_SIMSPEED_4))
                curSimSpeed = 4;
            else
                curSimSpeed = 2;
            Main::simSpeed = curSimSpeed;
            itoa(curSimSpeed, (char *)numStr, 10);
            WritePrivateProfileString("Game Configuration",
                                      "simulation speed",
                                      numStr, Main::iniFileName);
            EndDialog(hDlg, curSimSpeed);
            return TRUE;

        case BTN_CANCEL:
            EndDialog(hDlg, 0);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

// In 386 mode the compiler sign-extends the number of seconds before
// storing the result in the 32-bit huntTime field.


// Display the current hunting time in seconds. Save the selected
// interval only when the player chooses OK. A cancel result of zero
// leaves the previous setting intact.
int far pascal HuntTimeDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int curHuntTime;
    signed char numStr[4];
    RECT dlgRect, parentRect;
    POINT centerPt;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Center the dialog over the parent window.
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);

        // Choose the longest preset that fits, with a minimum of 20 seconds.
        curHuntTime = Main::huntTime;
        if (curHuntTime >= 120)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_120, TRUE);
        else if (curHuntTime >= 60)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_60, TRUE);
        else if (curHuntTime >= 40)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_40, TRUE);
        else
            CheckDlgButton(hDlg, RBTN_HUNTTIME_20, TRUE);
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            // The stored duration is in seconds, even for the two-minute preset.
            if (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_120))
                curHuntTime = 120;
            else if (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_60))
                curHuntTime = 60;
            else if (IsDlgButtonChecked(hDlg, RBTN_HUNTTIME_40))
                curHuntTime = 40;
            else
                curHuntTime = 20;
            Main::huntTime = curHuntTime;
            itoa(curHuntTime, (char *)numStr, 10);
            WritePrivateProfileString("Game Configuration",
                                      "hunt time",
                                      numStr, Main::iniFileName);
            EndDialog(hDlg, curHuntTime);
            return TRUE;

        case BTN_CANCEL:
            EndDialog(hDlg, 0);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

// Hunt results dialog strings, in the order used by the resource table.
enum {
    kEmptyHanded = 0x3b6, kYouShot, POUNDS, POUND,
    kCarryOnly, kPoundsCarried, kWithParty, kOnYourOwn,
    kNoRoom, kRoomFor, kPoundsInWagon, kPoundInWagon,
    kYouUsed, kBullets, kBullet, kNoBullets, kScarcityWarning
};
struct HuntResultsDlgInfo {
    DIBObj okUp, okDown;
    HuntResultsInfo *hr;
};
// HuntResultsDlgInfo occupies 60 bytes in the Win16 build.
void PaintHuntResultsDlg(HWND hDlg, HuntResultsInfo *hr);
int far pascal HuntResultsDlgProc(HWND hDlg, unsigned short iMsg,
                                 unsigned short wParam, long lParam)
{
    RECT dlgRect, parentRect;
    POINT centerPt;
    HuntResultsDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Center the dialog over the parent window.
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);

        // The dialog owns the button images. The caller owns the hunt totals.
        dlgInfo = new HuntResultsDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                       "HuntResultsDlgProc", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }

        dlgInfo->hr = (HuntResultsInfo *)lParam;

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLong(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (HuntResultsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        break;

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_ERASEBKGND:
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        if (GetUpdateRect(hDlg, &dlgRect, FALSE))
            FillRect(wParam, &dlgRect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        dlgInfo = (HuntResultsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        PaintHuntResultsDlg(hDlg, dlgInfo->hr);
        return TRUE;

    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (HuntResultsDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Release restores the raised OK button.
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_OK:
            EndDialog(hDlg, 0);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

// The hunt result has three weights. The player sees how much was
// shot, how much the party could carry and how much actually fit in
// the wagon. The journal uses the same figures later in this file.

// Build each sentence in place. Start the next string at the current
// terminator and give LoadString the space left in the buffer.

// Show the meat collected and ammunition spent, with the appropriate units.
void PaintHuntResultsDlg(HWND hDlg, HuntResultsInfo *hr)
{
    int textHeight;
    signed char text[200];
    signed char numStr[20];
    HDC hDC;
    tagRECT dlgRect;
    tagPAINTSTRUCT ps;
    tagTEXTMETRIC tm;
    unsigned int theString;

    hDC = BeginPaint(hDlg, &ps);
    GetClientRect(hDlg, &dlgRect);
    GetTextMetrics(hDC, &tm);
    SetBkMode(hDC, TRANSPARENT);

    // Describe the entire kill before accounting for the carrying limit.
    if (hr->poundsShot > 0) {
        memset(numStr, 0, sizeof numStr);
        itoa(hr->poundsShot, numStr, 10);
        if (hr->poundsShot == 1)
            theString = POUND;
        else
            theString = POUNDS;

        LoadString(Main::hInstance, kYouShot, text, sizeof text);
        strcat(text, numStr);
        LoadString(Main::hInstance, theString, text + strlen(text),
                   sizeof text - strlen(text));
    } else {
        LoadString(Main::hInstance, kEmptyHanded, text, sizeof text);
    }

    // Compare the meat shot with the amount added to the wagon.
    if (hr->poundsShot == hr->poundsAccumulated) {
        // No explanation of the carrying limit is needed.
        strcat(text, (const signed char *)".");
    } else if (hr->poundsAccumulated < hr->poundsCarriedBack) {
        // The wagon had less room than the hunters brought back.
        if (!hr->poundsAccumulated)
            LoadString(Main::hInstance, kNoRoom, text + strlen(text),
                       sizeof text - strlen(text));
        else {
            memset(numStr, 0, sizeof numStr);
            itoa(hr->poundsAccumulated, numStr, 10);
            if (hr->poundsAccumulated == 1)
                theString = kPoundInWagon;
            else
                theString = kPoundsInWagon;
            LoadString(Main::hInstance, kRoomFor, text + strlen(text),
                       sizeof text - strlen(text));
            strcat(text, numStr);
            LoadString(Main::hInstance, theString, text + strlen(text),
                       sizeof text - strlen(text));
        }
    } else if (hr->poundsShot > hr->poundsAccumulated) {
        // Carrying capacity limited the amount brought back from the hunt.
        memset(numStr, 0, sizeof numStr);
        itoa(hr->poundsAccumulated, numStr, 10);
        LoadString(Main::hInstance, kCarryOnly, text + strlen(text),
                   sizeof text - strlen(text));
        strcat(text, numStr);
        LoadString(Main::hInstance, kPoundsCarried, text + strlen(text),
                   sizeof text - strlen(text));
        if (usergame->PeopleCount() > 1)
            LoadString(Main::hInstance, kWithParty, text + strlen(text),
                       sizeof text - strlen(text));
        else
            LoadString(Main::hInstance, kOnYourOwn, text + strlen(text),
                       sizeof text - strlen(text));
    }
    textHeight = DrawText(hDC, text, strlen(text), &dlgRect,
                          DT_CENTER | DT_WORDBREAK);
    dlgRect.top += textHeight + tm.tmHeight;
    memset(text, 0, sizeof text);

    // The ammunition count gets a separate paragraph.
    if (hr->bulletsUsed > 0) {
        memset(numStr, 0, sizeof numStr);
        itoa(hr->bulletsUsed, numStr, 10);
        LoadString(Main::hInstance, kYouUsed, text, sizeof text);
        strcat(text, numStr);
        unsigned int theString;
        if (hr->bulletsUsed == 1)
            theString = kBullet;
        else
            theString = kBullets;

        LoadString(Main::hInstance, theString, text + strlen(text),
                   sizeof text - strlen(text));
    } else {
        LoadString(Main::hInstance, kNoBullets, text, sizeof text);
    }
    textHeight = DrawText(hDC, text, strlen(text), &dlgRect,
                          DT_CENTER | DT_WORDBREAK);
    if (hr->poundsShot > 0) {
        dlgRect.top += textHeight + tm.tmHeight;
        memset(text, 0, sizeof text);
        LoadString(Main::hInstance, kScarcityWarning, text, sizeof text);
        DrawText(hDC, text, strlen(text), &dlgRect, DT_CENTER | DT_WORDBREAK);
    }
    EndPaint(hDlg, &ps);
}

// MainWindow::CheckGameSave asks for a decision before leaving a game
// with unsaved changes. Pass the button ID back to that routine.
//
// Yes asks the caller to save. Both Yes and No clear newGameData.
// Cancel keeps the current game open with its changes still pending.
//
// The prompt can appear as the main window closes, so it is centered
// on the desktop. Returning zero after SetFocus leaves Yes selected
// when Windows finishes initializing the dialog.
int far pascal CheckGameSaveDlgProc(HWND hDlg, unsigned short iMsg,
                                    unsigned short wParam, long lParam)
{
    // Both rectangles are in screen coordinates.
    RECT dlgRect, parentRect;
    POINT centerPt;

    switch (iMsg) {

    case WM_INITDIALOG:
        // Use the full desktop, including the area behind the main window.
        GetWindowRect(hDlg, &dlgRect);
        GetWindowRect(GetDesktopWindow(), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect),
                     SWP_NOZORDER);
        SetFocus(GetDlgItem(hDlg, BTN_YES));
        return 0;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_YES:
        case BTN_NO:
            EndDialog(hDlg, wParam);
            return 1;
        case BTN_CANCEL:
            EndDialog(hDlg, wParam);
            return 1;
        }
        return 0;
    }
    return 0;
}

// The two classes share a contiguous block of initialized data.
HINSTANCE Main::hInstance = 0;
HINSTANCE Main::hSuppInst = 0;
HINSTANCE Main::hPrevInstance = 0;
HACCEL Main::hAccelerators = 0;
int Main::nCmdShow = 0;

HPALETTE Main::hPal = 0;
HBRUSH Main::hBackBrush = 0;
HBRUSH Main::hEditBrush = 0;

HWND Main::hNonModalDlg = 0;
HWND Main::hNonModalChild1 = 0;
HWND Main::hNonModalChild2 = 0;

HFONT Main::hFont = 0;
HFONT Main::hSmallFont = 0;

signed char *Main::iniFileName = "oregon.ini";
int Main::simSpeed = 0;
unsigned long Main::huntTime = 0;
int Main::soundOn = 0;
int Main::musicOn = 0;
int Main::enableLegends = 0;
int Main::enableEpitaphs = 0;

int Main::newGameData = 0;
int Main::newLogData = 0;
int Main::working = 0;
int Main::cdROMversion = 0;

signed char MainWindow::szClassName[14] = "OTMainWindow";
int MainWindow::registered = 0;

// Win16 USER takes far pointers to the queue entry.
// Each call reuses the same 18-byte MSG on the stack.

// Give shortcuts and modeless dialogs first chance at each message.
int Main::MessageLoop()
{
    MSG msg;

    while (GetMessage(&msg, 0, 0, 0)) {
        // Pass each modeless dialog only the messages left by the previous one.
        if (!TranslateAccelerator(msg.hwnd, hAccelerators, &msg)) {
            if (!IsWindow(hNonModalDlg) ||
                !IsDialogMessage(hNonModalDlg, &msg)) {
                if (!IsWindow(hNonModalChild1) ||
                    !IsDialogMessage(hNonModalChild1, &msg)) {
                    if (!IsWindow(hNonModalChild2) ||
                        !IsDialogMessage(hNonModalChild2, &msg)) {
                        TranslateMessage(&msg);
                        DispatchMessage(&msg);
                    }
                }
            }
        }
    }
    return msg.wParam;
}

// Message templates distinguish the leader alone from a surviving party.
enum {
    kNoMeatParty = 0x3c8, kNoMeatAlone,
    kAllMeatLoaded = 0x3cb,
    kCarryLimitParty = 0x3cd, kCarryLimitAlone,
    kWagonFull, kSomeRoomParty, kSomeRoomAlone
};

// Build the hunt summary before travel resumes. The hunters may have shot
// more meat than they can carry. Of the meat they bring back, only the
// amount that fits in the wagon is added to the food supply.
//
// SetSupply fills @S with the total shot. If only part of it reached
// the wagon, SetEntity fills @N with the weight actually loaded.
void MainWindow::BuildHuntResultsMsg(HuntResultsInfo *hr)
{
    signed char text1[200], text2[200];

    int theString;

    if (hr->poundsShot == 0) {
        // Choose the form of address from the surviving party size.
        if (usergame->PeopleCount() > 1)
            usermessage.FillInMessage(kNoMeatParty);
        else
            usermessage.FillInMessage(kNoMeatAlone);
    } else if (hr->poundsAccumulated == hr->poundsShot) {
        // One weight suffices when none of the meat was lost.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsAccumulated, text1, 10);
        if (hr->poundsAccumulated == 1)
            theString = POUND;
        else
            theString = POUNDS;
        LoadString(Main::hInstance, theString, text1 + strlen(text1),
                   sizeof text1 - strlen(text1));
        usermessage.SetSupply(text1);
        usermessage.FillInMessage(kAllMeatLoaded);
    } else if (hr->poundsAccumulated == hr->poundsCarriedBack) {
        // The hunters carried less than they shot, but the whole load fit.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, text1 + strlen(text1),
                   sizeof text1 - strlen(text1));
        usermessage.SetSupply(text1);
        memset(text2, 0, sizeof text2);
        itoa(hr->poundsAccumulated, text2, 10);
        LoadString(Main::hInstance, POUNDS, text2 + strlen(text2),
                   sizeof text2 - strlen(text2));
        usermessage.SetEntity(text2);
        if (usergame->PeopleCount() > 1)
            usermessage.FillInMessage(kCarryLimitParty);
        else
            usermessage.FillInMessage(kCarryLimitAlone);
    } else if (hr->poundsAccumulated > 0) {
        // The wagon held only part of the load.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, text1 + strlen(text1),
                   sizeof text1 - strlen(text1));
        usermessage.SetSupply(text1);
        memset(text2, 0, sizeof text2);
        if (hr->poundsAccumulated == 1)
            theString = POUND;
        else
            theString = POUNDS;
        itoa(hr->poundsAccumulated, text2, 10);
        LoadString(Main::hInstance, theString, text2 + strlen(text2),
                   sizeof text2 - strlen(text2));
        usermessage.SetEntity(text2);
        if (usergame->PeopleCount() > 1)
            usermessage.FillInMessage(kSomeRoomParty);
        else
            usermessage.FillInMessage(kSomeRoomAlone);
    } else {
        // There was no room for any of the meat.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, text1 + strlen(text1),
                   sizeof text1 - strlen(text1));
        usermessage.SetSupply(text1);
        usermessage.FillInMessage(kWagonFull);
    }

}

// OREGON.CPP, lines 731-1020. Main window checks and initialization.
// Help topics follow the current screen, even when a dialog has focus.

// CallHelp uses doubleword assignments even after the preceding dialog code.

void MainWindow::CallHelp()
{
    unsigned long topic;

    // Rafting and the end screens all open the first help topic.
    if (appState == title_state)
        topic = 0x401;
    else if (appState == whoami_state)
        topic = 0x402;
    else if (appState == travel_state)
        topic = 0x405;
    else if (appState == hunt_state)
        topic = 0x1003;
    else if (appState == raft_state)
        topic = 1;
    else if (appState == edit_state)
        topic = 0x141c;
    else if (appState == willvall_state)
        topic = 1;
    else if (appState == score_state)
        topic = 1;
    else if (appState == death_state)
        topic = 1;
    else
        topic = 1;

    WinHelp(hWnd, "oregon.hlp", HELP_CONTEXT, topic);
}


// Only a trip with pending changes needs a save prompt.

int MainWindow::CheckGameSave()
{
    // A cancelled save prompt keeps the game open.

    int retval;
    int finishExit = 1;
    DLGPROC dlgProcInst;

    if (appState == travel_state && Main::newGameData) {

        dlgProcInst = MakeProcInstance((FARPROC)CheckGameSaveDlgProc,
                                      Main::hInstance);
        retval = DialogBox(Main::hInstance,
                           MAKEINTRESOURCE(DLG_CHECK_SAVE_GAME),
                           hWnd,
                           dlgProcInst);
        FreeProcInstance(dlgProcInst);
        if (retval == BTN_YES) {
            // Save and discard both clear the pending change.
            SaveGame(hWnd);
            Main::newGameData = 0;
        } else if (retval == BTN_NO) {

            Main::newGameData = 0;
        } else {

            finishExit = 0;
        }
    }
    return finishExit;
}

// Retain the separate return paths for the journal and score checks.
// OREGON.CPP, lines 798-820. Both choices clear the journal change flag.
// Return 1 only when the player asked to export.
int MainWindow::CheckLogSave()
{

    // The journal belongs to the completed trip. After this choice
    // the next trip starts with a clean change flag even when the
    // player declined to export the entries.

    if (Main::newLogData) {
        if (MessageBox(hWnd, OT_TEXT_SAVE_JOURNAL,
                       "Game Over", MB_YESNO) == IDYES) {
            ExportLog(hWnd);
            Main::newLogData = 0;
            return 1;
        } else {

            Main::newLogData = 0;
            return 0;
        }
    } else

        return 0;

}

// Only arrival in the Willamette Valley qualifies for the score screen.
// OREGON.CPP, lines 825-831.

int MainWindow::CheckScore()
{
    if (appState == willvall_state)
        return 1;
    else
        return 0;
}

// Detect palette support before selecting brushes and animation colors.

// Palette cycling requires both an eight-bit mode and a palette device.
void MainWindow::CheckVideoMode()
{
    HDC tempDC;
    int devcaps;

    video_256 = 1;

    tempDC = GetDC(hWnd);
    devcaps = GetDeviceCaps(tempDC, BITSPIXEL);
    if (devcaps != 8)
        video_256 = 0;
    else {
        devcaps = GetDeviceCaps(tempDC, RASTERCAPS);
        if (!(devcaps & RC_PALETTE))
            video_256 = 0;
    }
    ReleaseDC(hWnd, tempDC);

    // InitPalette uses this flag to reserve the animated colors.
    // CreateBrushes uses it to decide whether to ask Windows for
    // the nearest available color for the window background.

}

// Stop sending messages to the old dialog before opening another.

// Offer to save the journal after a death or final score.
void MainWindow::CleanupChildren()
{
    if (appState == death_state ||
        appState == score_state)
        CheckLogSave();

    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));
    if (IsWindow(Main::hNonModalDlg)) {
        DestroyWindow(Main::hNonModalDlg);
        Main::hNonModalDlg = 0;
        FreeProcInstance(nonModalDlgProcInst);
    }
}

// A palette-relative brush keeps the background color distinct from
// the solid white used for the text editor.
// On other displays, ask Windows for the closest available color.
void MainWindow::CreateBrushes()
{
    HDC hDC;

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    if (video_256)
        Main::hBackBrush = CreateSolidBrush(0x02000000L | 0x88f4fcL);
    else
        Main::hBackBrush = CreateSolidBrush(GetNearestColor(hDC, 0x88f4fcL));
    Main::hEditBrush = CreateSolidBrush(0xffffffL);
    ReleaseDC(hWnd, hDC);
}

// OREGON.CPP, lines 900-940.
// The CD pushes the window style as a double word.

void MainWindow::CreateMainWindow()
{
    int wndWidth, wndHeight;
    tagRECT rect;

    // The previous instance owns the class when it is still open.
    if (!registered && !Main::hPrevInstance) {
        Register();
        registered = 1;
    }

    // Allow space for the menu, caption and both borders around
    // the 640 by 440 client area.
    wndWidth = 2 * GetSystemMetrics(SM_CXBORDER)
             + 640;
    wndHeight = GetSystemMetrics(SM_CYCAPTION)
              + GetSystemMetrics(SM_CYMENU)
              + 2 * GetSystemMetrics(SM_CYBORDER) + 440;

    rect.left = 0;
    rect.top = 0;
    rect.right = wndWidth;
    rect.bottom = wndHeight;
    GetLastDlgLoc("Oregon Trail Window", &rect);

    // WndProc stores this pointer on receipt of WM_CREATE.
    hWnd = CreateWindow(szClassName,
                        "The Oregon Trail",
                        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                        rect.left,
                        rect.top,
                        wndWidth,
                        wndHeight,
                        0, 0,
                        Main::hInstance,
                        this);

    if (!hWnd)
        FatalAppExit(0, OT_TEXT_MAIN_WINDOW);

}

// Read the palette from the resource and create a Windows palette.

// Reserve the cycling colors only when the display can animate them.
int MainWindow::InitPalette()
{
    // The embedded resource has a file header ahead of its palette.
    struct PalRes {
        char header[20];
        unsigned int version, numEntries;
        PALETTEENTRY palEntry[256];
    };
    PalRes *palRes;

    int i;
    HDC hDC;
    HRSRC hResource;
    HGLOBAL hGlobal;

    HGLOBAL hLogPal;
    LOGPALETTE *logPal;

    // Resource 600, type 2008, supplies the original RGB values.
    hResource = FindResource(Main::hInstance, MAKEINTRESOURCE(600), MAKEINTRESOURCE(2008));
    if (!hResource)
        return 0;

    hGlobal = LoadResource(Main::hInstance, hResource);
    if (!hGlobal)
        return 0;

    palRes = (PalRes *)LockResource(hGlobal);
    // The palette header is followed by one RGB entry for each color.
    hLogPal = GlobalAlloc(GMEM_MOVEABLE, sizeof(LOGPALETTE) + 256 * sizeof(PALETTEENTRY));
    if (!hLogPal) {
        UnlockResource(hGlobal);
        FreeResource(hGlobal);
        return 0;
    }
    logPal = (LOGPALETTE *)GlobalLock(hLogPal);

    logPal->palVersion = 0x300;
    logPal->palNumEntries = palRes->numEntries;

    for (i = 0; i < palRes->numEntries; ++i) {
        logPal->palPalEntry[i].peRed   = palRes->palEntry[i].peRed;
        logPal->palPalEntry[i].peGreen = palRes->palEntry[i].peGreen;
        logPal->palPalEntry[i].peBlue  = palRes->palEntry[i].peBlue;
        logPal->palPalEntry[i].peFlags = 0;
    }

    UnlockResource(hGlobal);
    FreeResource(hGlobal);

    // Keep animated colors distinct even when their RGB values coincide.
    if (video_256) {
        for (i = clr_water_cycle; i < clr_water_cycle + num_water_colors; ++i)
            logPal->palPalEntry[i].peFlags = PC_RESERVED | PC_NOCOLLAPSE;

        for (i = clr_fire_cycle; i < clr_fire_cycle + num_fire_colors; ++i)
            logPal->palPalEntry[i].peFlags = PC_RESERVED | PC_NOCOLLAPSE;

        logPal->palPalEntry[clr_sky].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
        logPal->palPalEntry[clr_ground].peFlags = PC_RESERVED | PC_NOCOLLAPSE;
    }

    Main::hPal = CreatePalette(logPal);
    UnrealizeObject(Main::hPal);

    hDC = GetDC(hWnd);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    ReleaseDC(hWnd, hDC);

    // CreatePalette has copied the entries.
    GlobalUnlock(hLogPal);
    GlobalFree(hLogPal);

    return 1;
}

// OREGON.CPP, lines 1025-1543.
// Frame, splash screen, window procedure and lifetime.

void MainWindow::LoadFrame()
{
    tagRECT rect;

    // Move the lower frame up if it would extend below the client area.
    GetClientRect(hWnd, &rect);
    frame1.LoadRes(Main::hInstance, FRAME1);
    frame2.LoadRes(Main::hInstance, FRAME2);
    frame3.LoadRes(Main::hInstance, FRAME3);
    frame4.LoadRes(Main::hInstance, FRAME4);
    if (frame4.rect.bottom > rect.bottom) {
        frame4.y = frame4.rect.top = rect.bottom - frame4.height;
        frame4.rect.bottom = rect.bottom;
    }
}

// Clamp the splash to the client area. The source DIB itself keeps its
// original dimensions, so the destination rectangle controls the fit.

void MainWindow::LoadSplash()
{
    tagRECT rect;
    // Allow ten pixels on each side of the splash image.
    GetClientRect(hWnd, &rect);
    splash = new DIBObj(Main::hInstance, SPLASH);
    if (splash->height > rect.bottom - rect.top - 20) {
        splash->height = rect.bottom - rect.top - 20;
        splash->rect.bottom = splash->rect.top + splash->height;
    }
    if (splash->width > rect.right - rect.left - 20) {
        splash->width = rect.right - rect.left - 20;
        splash->rect.right = splash->rect.left + splash->width;
    }
}

// The frame owns the sequence of game windows. Each child sends an
// OTM message when it finishes. LocalWndProc checks the result and
// moves to the next screen or returns to the current trip.
long MainWindow::LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam)
{
    enum { kHuntLimit = 200, kSoloHuntLimit = 100 };
    RECT rect;
    HDC hDC;
    HWND hDlg;

    switch (iMessage) {
    case WM_CREATE:
        return 0;
    case WM_DESTROY:

        CheckGameSave();
        CleanupChildren();
        // The journal survives closing the travel window. Offer to save
        // it once more on exit from the valley.
        if (appState == willvall_state)
            CheckLogSave();
        DeleteGlobalLogBuf();
        GetWindowRect(hWnd, &rect);
        if (!IsIconic(hWnd))
            SaveLastDlgLoc("Oregon Trail Window", &rect);

        WinHelp(hWnd, 0, HELP_QUIT, 0);
        PostQuitMessage(0);
        return 0;
    case WM_QUERYENDSESSION:

        if (CheckGameSave())
            return TRUE;
        else
            return FALSE;
    case WM_ERASEBKGND:

        // Paint draws the frame. Suppress the normal background erasure.
        return TRUE;
    case WM_PALETTECHANGED:

        if (hWnd == wParam || wParam == Main::hNonModalDlg)
            return 0;
    case WM_QUERYNEWPALETTE:
        // A palette change from another window falls through here.
        // Repaint only if realizing our palette changed an entry.
        hDC = GetDC(hWnd);
        SelectPalette(hDC, Main::hPal, 0);
        unsigned int num_changed = RealizePalette(hDC);
        ReleaseDC(hWnd, hDC);

        if (num_changed > 0)
            InvalidateRect(hWnd, 0, TRUE);

        return num_changed;
    case WM_ACTIVATEAPP:

        if (IsWindow(Main::hNonModalDlg)) {
            if (!wParam) {
                PostMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
            } else if (!IsIconic(hWnd)) {
                UnrealizeObject(Main::hPal);
                InvalidateRect(Main::hNonModalDlg, 0, TRUE);
                PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            }
        }
        return 0;
    case WM_PAINT:

        Paint();
        return 0;
    case WM_SIZE:
        // Minimizing ends the splash timer. On restore, go directly to
        // the title or restart the active dialog timer.
        if (wParam == SIZE_MINIMIZED && appState == splash_state) {
            KillTimer(hWnd, SPLASH_TIMER_ID);
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        } else if (wParam == SIZE_RESTORED) {
            if (appState == splash_state) {
                PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
                if (Main::cdROMversion)
                    CloseMCI();
                else
                    CloseMidi();
            } else {
                if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
                    PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
            }
        }
        return 0;
    case WM_TIMER:

        if (wParam == SPLASH_TIMER_ID) {
            KillTimer(hWnd, SPLASH_TIMER_ID);
            showSplash = 0;
            Main::working = 0;
            SetCursor(LoadCursor(0, IDC_ARROW));
            PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
            delete splash;
            splash = 0;
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
            return 0;
        } else
            return TRUE;
    case WM_SETCURSOR:

        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }
    case WM_MENUSELECT:

        // A null menu and all selection flags set mean the menu closed.
        if (HIWORD(lParam) == 0 && LOWORD(lParam) == 0xffff) {
            // Let the active dialog resume animation when the menu releases control.
            if (IsWindow(Main::hNonModalDlg) &&
                !IsIconic(Main::hNonModalDlg))
                PostMessage(Main::hNonModalDlg, OTM_MENU_CLOSE, 0, 0);
            return TRUE;
        } else {
            if (Main::hNonModalDlg)
                PostMessage(Main::hNonModalDlg, OTM_PAUSE, 0, 0);
            SetMenus(wParam);
            return 0;
        }
    case WM_SYSCOMMAND:

        if (wParam == SC_CLOSE) {
            if (CheckScore())
                PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
            else if (CheckGameSave())
                DestroyWindow(hWnd);

        } else
            return DefWindowProc(hWnd, iMessage, wParam, lParam);
    case WM_COMMAND:

        if (wParam >= IDM_NEWGAME && wParam <= IDM_EXIT)
            ProcessFileMenu(wParam, lParam);
        else if (wParam >= IDM_UNDO && wParam <= IDM_DELETE)
            ProcessEditMenu(wParam, lParam);
        else if (wParam >= IDM_INTRODUCTION && wParam <= IDM_HUNT)
            ProcessGameMenu(wParam, lParam);
        else if (wParam >= IDM_HLPCONTENTS && wParam <= IDM_ABOUT)
            ProcessHelpMenu(wParam, lParam);
        return 0;
    case OTM_SHOW_TITLE:
        // The old journey and its journal end at the title screen.
        CleanupChildren();
        DeleteGlobalLogBuf();
        showSplash = 0;
        Main::newGameData = 0;
        Main::newLogData = 0;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)TitleDlgProc,
                                               Main::hInstance);
        CreateDialogParam(Main::hInstance,
                          MAKEINTRESOURCE(211),
                          hWnd,
                          nonModalDlgProcInst,
                          appState);
        appState = title_state;
        return 0;
    case OTM_NEW_JOURNEY:

        CleanupChildren();
        usergame->NewGame();
        firstShop = 1;

        // Allocate a journal before creating the first travel dialog.
        if (!NewGlobalLogBuf())
            return 0;

        // The new journey starts in Independence.
        landmark->InitData(independence);
        appState = welcome_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WelcomeDlgProc, Main::hInstance);
        CreateDialogParam(Main::hSuppInst,
                          MAKEINTRESOURCE(212),
                          hWnd,
                          nonModalDlgProcInst,
                          (LPARAM)usergame);
        return 0;
    case OTM_CHOOSE_PARTY:

        CleanupChildren();
        appState = whoami_state;
        usergame->InitNames();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WhoAmIDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(213),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_CHOOSE_START_DATE:

        CleanupChildren();
        appState = startdate_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)StartDateDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hSuppInst,
                     MAKEINTRESOURCE(214),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_SHOW_STORE:

        CleanupChildren();
        appState = store_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)StoreDlgProc,
                                               Main::hInstance);
        CreateDialogParam(Main::hSuppInst,
                          MAKEINTRESOURCE(215),
                          hWnd,
                          nonModalDlgProcInst,
                          firstShop);
        return 0;
    case OTM_SHOW_TRAIL:

        CleanupChildren();
        appState = travel_state;
        firstShop = 0;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)TravelDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(216),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_START_HUNT:

        appState = hunt_state;
        CleanupChildren();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)HuntDlgProc,
                                               Main::hInstance);
        hDlg = CreateDialogParam(Main::hInstance,
                                 MAKEINTRESOURCE(DLG_HUNT),
                                 hWnd,
                                 nonModalDlgProcInst,
                                 appState != travel_state);
        if (hDlg)
            PostMessage(hDlg, OTM_START_HUNT, 0, 0);
        return 0;
    case OTM_HUNT_RESULTS:
        // The results dialog distinguishes what the party carried back
        // from what actually fits in the wagon.
        HuntResultsInfo *hr = (HuntResultsInfo *)lParam;
        hr->poundsCarriedBack = hr->poundsShot;
        if (usergame->PeopleCount() > 1 && hr->poundsCarriedBack > kHuntLimit)
            hr->poundsCarriedBack = kHuntLimit;
        else if (usergame->PeopleCount() == 1 && hr->poundsCarriedBack > kSoloHuntLimit)
            hr->poundsCarriedBack = kSoloHuntLimit;
        if (hr->poundsCarriedBack + usergame->GetTotalFood() > 2000)
            // Leave the existing provisions in place.
            hr->poundsAccumulated = 2000 - usergame->GetTotalFood();
        else
            hr->poundsAccumulated = hr->poundsCarriedBack;

        DLGPROC thisDlgProcInstance;
        thisDlgProcInstance = MakeProcInstance((FARPROC)HuntResultsDlgProc,
                                               Main::hInstance);
        DialogBoxParam(Main::hInstance, MAKEINTRESOURCE(DLG_HUNT_RESULTS), hWnd,
                       thisDlgProcInstance, (LPARAM)hr);
        FreeProcInstance(thisDlgProcInstance);

        usergame->SetBullets(usergame->GetBullets() - hr->bulletsUsed);
        usergame->SetPerishableFood(usergame->GetPerishableFood() +
                                          hr->poundsAccumulated);

        if (hr->poundsShot > 0)
            usergame->SetLastHunt(usergame->GetTotalMiles());

        // The results dialog can change the game inventory.
        // Build the message afterwards so it describes the food
        // actually kept by the party.
        BuildHuntResultsMsg(hr);

        appState = travel_state;
        return 0;
    case OTM_START_RAFTING:

        CleanupChildren();
        appState = raft_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)RaftDlgProc,
                                               Main::hInstance);
        hDlg = CreateDialog(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_RAFT),
            hWnd,
            nonModalDlgProcInst);
        if (hDlg)
            PostMessage(hDlg, OTM_START_RAFTING, 0, 0);
        return 0;
    case OTM_RAFTING_FINISHED:

        if (usergame->PeopleCount() > 0)
            PostMessage(hWnd, OTM_ARRIVE_IN_VALLEY, 0, 0);
        else
            PostMessage(hWnd, OTM_SHOW_DEATH, 0, 0);
        return 0;
    case OTM_JOURNAL_SETFOCUS:

        appState = edit_state;
        hEditBox = wParam;
        return 0;
    case OTM_JOURNAL_KILLFOCUS:

        appState = travel_state;
        hEditBox = 0;
        return 0;
    case OTM_ARRIVE_IN_VALLEY:
        // Use the same modeless creation path as the score screen.
        CleanupChildren();
        appState = willvall_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)WillVallDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(219),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_SHOW_VALLEY_SUMMARY:

        CleanupChildren();
        appState = score_state;
        nonModalDlgProcInst = MakeProcInstance((FARPROC)ScoreDlgProc,
                                               Main::hInstance);
        CreateDialog(Main::hInstance,
                     MAKEINTRESOURCE(220),
                     hWnd,
                     nonModalDlgProcInst);
        return 0;
    case OTM_SHOW_DEATH:
        // The death dialog receives the previous application state.
        CleanupChildren();
        nonModalDlgProcInst = MakeProcInstance((FARPROC)DeathDlgProc,
                                               Main::hInstance);
        CreateDialogParam(Main::hInstance,
                          MAKEINTRESOURCE(221),
                          hWnd,
                          nonModalDlgProcInst,
                          appState);
        appState = death_state;
        return 0;
    default:

        return DefWindowProc(hWnd, iMessage, wParam, lParam);
    }
}

// Prepare the window and its resources before showing the splash.
// Window messages can arrive as soon as the frame exists, so its
// state and child handles need initial values first.
MainWindow::MainWindow()
{

    // The wait cursor stays active through the opening display.
    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

    // The title screen has not been created yet.
    appState = no_state;

    // The frame can exist without a modeless child.
    Main::hNonModalDlg = 0;

    // Edit commands acquire their target when the journal gets focus.
    hEditBox = 0;

    // Several dialogs load their templates from the support DLL.
    // Their procedures still belong to the executable.
    Main::hSuppInst = LoadLibrary("oregonsp.dll");
    if (Main::hSuppInst < HINSTANCE_ERROR)
        FatalAppExit(0, OT_TEXT_LIBRARY_LOAD);

    // The first word in RCDATA resource 200 identifies the CD edition.
    // Copy it before releasing the resource.
    HRSRC hResource = FindResource(Main::hSuppInst, MAKEINTRESOURCE(200), RT_RCDATA);
    if (!hResource)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

    HGLOBAL hGlobal = LoadResource(Main::hSuppInst, hResource);
    if (!hGlobal)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

    int *temp_ptr;
    temp_ptr = (int *)LockResource(hGlobal);
    if (!temp_ptr)
        FatalAppExit(0, OT_TEXT_RESOURCE_ACCESS);

    Main::cdROMversion = *temp_ptr;
    UnlockResource(hGlobal);
    FreeResource(hGlobal);

    // The display mode determines which palette entries are reserved.
    CreateMainWindow();
    CheckVideoMode();
    InitPalette();
    LoadSplash();
    LoadFrame();
    CreateBrushes();

    // Show can dispatch a paint message immediately.
    showSplash = 1;
    Show(Main::nCmdShow);
    DrawMenuBar(hWnd);
    appState = splash_state;

    SetupFonts();
    SetupGameConfig();

    // Two settings control the opening sequence.
    //
    //     Resource 200              Chooses the edition.
    //     Game Configuration        Supplies the Music preference.
    //
    // The preference applies to both editions. When enabled, the CD
    // opens the waveform through MCI. The other branch names a MIDI
    // file. The four MIDI entry points in the CD executable return
    // immediately, even though these calls are still present.
    //
    // The splash lifetime is controlled by the frame timer. Paint
    // starts it when drawing the splash, and WM_TIMER posts a request
    // for the title window. Minimizing the frame cancels the timer.
    // Restoring it posts the same request from WM_SIZE.
    //
    // Both paths close the device selected here.

    if (Main::musicOn) {
        if (Main::cdROMversion) {
            OpenMCI(hWnd, "logo.wav");
            PlayMCI();
        } else {
            OpenMidi(hWnd, "logo.mid");
            PlayMidi(0);
        }
    }

    // These shortcuts belong to the frame until a dialog replaces them.
    Main::hAccelerators = LoadAccelerators(Main::hInstance, "OTHOTKEYS");

    // Create the journey record before the message loop starts.
    InitGameData();

}

// Release the resources owned by the main window. Its children
// have already been cleaned up by WM_DESTROY. A splash bitmap
// can still exist if the timer did not finish.
MainWindow::~MainWindow()
{
    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

    FreeLibrary(Main::hSuppInst);

    DeleteObject(Main::hFont);
    DeleteObject(Main::hSmallFont);
    if (Main::hBackBrush)
        DeleteObject(Main::hBackBrush);
    if (Main::hEditBrush)
        DeleteObject(Main::hEditBrush);
    if (Main::hPal)
        DeleteObject(Main::hPal);

    if (splash)
        delete splash;
    // Release the party, landmark, grave and event data after the splash.
    CleanupGameData();

    SetCursor(LoadCursor(0, IDC_ARROW));
}

// The non-CD splash screen adds the licensee from PRODUCT.PF.
// Paint the four edges of the frame in either edition.

void MainWindow::Paint()
{
    HDC hDC;

    tagPAINTSTRUCT ps;

    hDC = BeginPaint(hWnd, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    // The frame remains visible behind each of the child dialogs.
    frame1.Display(hDC, 0, 0);
    frame2.Display(hDC, 0, 0);
    frame3.Display(hDC, 0, 0);
    frame4.Display(hDC, 0, 0);

    if (showSplash) {
        splash->Display(hDC, 0, 0);
        if (!Main::cdROMversion)
            DisplayIdent(hDC);
        hTimer = SetTimer(hWnd, SPLASH_TIMER_ID, SPLASH_TIMEOUT, 0);
    }

    // The next repaint restarts the timer while the splash is visible.
    EndPaint(hWnd, &ps);
}

// PRODUCT.PF supplies the licensee name for the splash screen.
void DisplayIdent(HDC hDC)
{
    FILE *fp;
    ident_struct ident;
    unsigned int retval;

    fp = _fsopen("product.pf", "rb", 0x20);
    if (!fp)
        FatalAppExit(0, OT_TEXT_IDENT_OPEN);

    retval = fread(&ident, sizeof ident, 1, fp);
    if (!retval) {
        fclose(fp);
        FatalAppExit(0, OT_TEXT_IDENT_READ);
    }
    fclose(fp);

    if (!ident.ident_flag)
        return;

    if (!strlen(ident.ident_string))
        FatalAppExit(0, OT_TEXT_IDENT_REQUIRED);

    unsigned long color = 0;
    SetTextColor(hDC, color);
    SetTextAlign(hDC, 6);
    SetBkMode(hDC, 1);
    SetBkMode(hDC, -1);
    TextOut(hDC, 320, 315, "Licensed to:", 12);
    TextOut(hDC, 320, 340, ident.ident_string, strlen(ident.ident_string));
}

// OREGON.CPP, lines 1610-1821 and 1851-2016.

long MainWindow::ProcessEditMenu(unsigned int menuItem, long lParam)
{
    // Edit commands belong to the journal control.
    // The rest of the game has no active text selection.

    if (!IsWindow(hEditBox))
        return 0;

    switch (menuItem) {
    case IDM_UNDO:
        PostMessage(hEditBox, EM_UNDO, 0, 0);
        break;

    case IDM_CUT:
        PostMessage(hEditBox, WM_CUT, 0, 0);
        break;

    case IDM_COPY:
        PostMessage(hEditBox, WM_COPY, 0, 0);
        break;

    case IDM_PASTE:
        PostMessage(hEditBox, WM_PASTE, 0, 0);
        break;

    case IDM_DELETE:
        PostMessage(hEditBox, WM_CLEAR, 0, 0);
        break;
    }

    return 0;
}

// Handle File commands for the current trip.
// If the party has reached the valley, show the score before closing
// or replacing the trip. The menu stays active between modal dialogs.
long MainWindow::ProcessFileMenu(unsigned int menuItem, long lParam)
{
    switch (menuItem) {

    case IDM_NEWGAME:
        if (CheckScore())
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        else
            PostMessage(hWnd, OTM_NEW_JOURNEY, 0, 0);

        break;

    // Let the player finish the current trip before loading another.
    case IDM_LOADGAME:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else {
            if (appState == death_state ||
                appState == willvall_state ||
                appState == score_state)
                CheckLogSave();

            // A newly loaded game needs its own journal buffer.
            if (!NewGlobalLogBuf())
                return 0;
            if (LoadGame(hWnd)) {
                PostMessage(hWnd, OTM_SHOW_TRAIL, 0, 0);
            } else
                DeleteGlobalLogBuf();
        }

        break;

    case IDM_SAVEGAME:
        if (IsWindow(Main::hNonModalDlg))
            SendMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        if (SaveGame(hWnd))
            Main::newGameData = 0;
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
        break;

    case IDM_SAVELOG:
        if (IsWindow(Main::hNonModalDlg))
            SendMessage(Main::hNonModalDlg, OTM_PAUSE_AUDIO, 0, 0);
        if (ExportLog(hWnd))
            Main::newLogData = 0;
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
        break;

    case IDM_CLOSE:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else if (CheckGameSave()) {
            CleanupChildren();
            PostMessage(hWnd, OTM_SHOW_TITLE, 0, 0);
        }
        break;

    case IDM_EXIT:
        if (CheckScore()) {
            PostMessage(hWnd, OTM_SHOW_VALLEY_SUMMARY, 0, 0);
        } else if (CheckGameSave()) {
            if (appState == death_state ||
                appState == willvall_state ||
                appState == score_state)
                CheckLogSave();

            DestroyWindow(hWnd);
        } else if (appState == death_state ||
                   appState == willvall_state ||
                   appState == score_state)
            CheckLogSave();

        break;
    }

    return 0;
}

// Sound and music toggles take effect directly. The other commands
// need a dialog procedure bound to this application instance.
// Release each procedure instance when its modal dialog returns.
long MainWindow::ProcessGameMenu(unsigned int menuItem, long lParam)
{
    DLGPROC dlgProcInstance;

    switch (menuItem) {
    case IDM_INTRODUCTION:
        dlgProcInstance = MakeProcInstance((FARPROC)IntroDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(203),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;

    case IDM_MUSIC:
        ToggleMusic();
        break;

    case IDM_SOUND:
        ToggleSound();
        break;

    case IDM_CLEARLIST:
        dlgProcInstance = MakeProcInstance((FARPROC)LegendDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_LEGENDS),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    // After the speed dialog closes, notify any open modeless dialog.
    case IDM_SIMULATION:
        dlgProcInstance = MakeProcInstance((FARPROC)SimSpeedDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_SIMSPEED),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        if (IsWindow(Main::hNonModalDlg))
            PostMessage(Main::hNonModalDlg, OTM_SIM_SPEED, 0, 0);
        break;

    case IDM_HUNT:
        dlgProcInstance = MakeProcInstance((FARPROC)HuntTimeDlgProc,
                                          Main::hInstance);
        DialogBox(Main::hInstance,
                  MAKEINTRESOURCE(DLG_HUNTTIME),
                  hWnd,
                  dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    }

    return 0;
}

// Help contents always opens the index. Topic help follows the current
// game screen and Help on Help goes to the Windows reference.

long MainWindow::ProcessHelpMenu(unsigned int menuItem, long lParam)
{
    DLGPROC dlgProcInstance;

    switch (menuItem) {
    case IDM_HLPCONTENTS:
        WinHelp(hWnd, "oregon.hlp", HELP_INDEX, 0);
        break;
    case IDM_HLPSEARCH:
        CallHelp();
        break;

    case IDM_HLPHELP:
        WinHelp(hWnd, "winhelp.hlp", HELP_HELPONHELP, 0);
        break;

    case IDM_ABOUT:
        dlgProcInstance = MakeProcInstance((FARPROC)AboutDlgProc,
                                          Main::hInstance);

        // About belongs to the main window, even over a game dialog.

        DialogBox(Main::hInstance, MAKEINTRESOURCE(200),
                  hWnd, dlgProcInstance);
        FreeProcInstance(dlgProcInstance);
        break;
    }

    return 0;
}

// OREGON.CPP, lines 1826-1846.
long far pascal WndProc(HWND, unsigned int, unsigned int, long);
// Reserve room in each window for the object pointer used by WndProc.
void MainWindow::Register()
{
    WNDCLASS wndclass;

    wndclass.style = CS_BYTEALIGNWINDOW;
    wndclass.lpfnWndProc = WndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = sizeof(Window *);
    wndclass.hInstance = Main::hInstance;
    if (Main::cdROMversion)
        wndclass.hIcon = LoadIcon(Main::hInstance, MAKEINTRESOURCE(OTCD_ICON));
    else
        wndclass.hIcon = LoadIcon(Main::hInstance, MAKEINTRESOURCE(OTWIN_ICON));
    wndclass.hCursor = LoadCursor(0, IDC_ARROW);
    wndclass.hbrBackground = 0;
    wndclass.lpszMenuName = "MAINMENU";
    wndclass.lpszClassName = szClassName;

    if (!RegisterClass(&wndclass))
        FatalAppExit(0, OT_TEXT_WINDOW_CLASS);
}

// File commands depend on the active screen. The last pass also checks
// the clipboard and selection before enabling commands in the journal.

void MainWindow::SetMenus(HMENU hMenu)
{
    if (!IsMenu(hMenu))
        return;

    // During the splash screen only the startup sequence can advance.
    switch (appState) {
    case no_state:
    case splash_state:
        // Wait for the timer to finish.
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // The title permits a new journey or a saved one.
    case title_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // The initial dialogs allow loading a trip until the player starts shopping.
    case welcome_state:
    case whoami_state:
    case startdate_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // Store and travel allow saving both the party and its journal.
    case store_state:
    case travel_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;

    // Keep Exit disabled while the editor owns the current selection.
    case edit_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // During a timed sequence the player can save but cannot close or exit.
    case hunt_state:
    case raft_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    // The valley summary precedes the score dialog.
    case willvall_state:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_GRAYED);
        break;

    default:
        EnableMenuItem(hMenu, IDM_NEWGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_LOADGAME, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SAVEGAME, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SAVELOG, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLOSE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_EXIT, MF_ENABLED);
        break;
    }

    // Game and Help commands have different restrictions from File.
    switch (appState) {
    case no_state:
    case splash_state:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_GRAYED);

        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_GRAYED);
        break;

    case title_state:
    case welcome_state:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_ENABLED);
        break;

    // Once the trip has started, the introduction is unavailable.
    default:
        EnableMenuItem(hMenu, IDM_INTRODUCTION, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_MUSIC, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SOUND, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_CLEARLIST, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_SIMULATION, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HUNT, MF_ENABLED);

        EnableMenuItem(hMenu, IDM_HLPCONTENTS, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPSEARCH, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_HLPHELP, MF_ENABLED);
        EnableMenuItem(hMenu, IDM_ABOUT, MF_ENABLED);
        break;
    }

    // In the journal editor, the edit control and clipboard determine each command.
    if (appState == edit_state && IsWindow(hEditBox)) {
        if (SendMessage(hEditBox, EM_CANUNDO, 0, 0) != 0)
            EnableMenuItem(hMenu, IDM_UNDO, MF_ENABLED);
        else
            EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        if (SendMessage(hEditBox, EM_GETSEL, 0, 0) > 0) {
            EnableMenuItem(hMenu, IDM_CUT, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_COPY, MF_ENABLED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_ENABLED);
        } else {
            EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
            EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
        }
        if (IsClipboardFormatAvailable(CF_TEXT) != 0)
            EnableMenuItem(hMenu, IDM_PASTE, MF_ENABLED);
        else
            EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
    } else {
        EnableMenuItem(hMenu, IDM_UNDO, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_CUT, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_COPY, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_PASTE, MF_GRAYED);
        EnableMenuItem(hMenu, IDM_DELETE, MF_GRAYED);
    }
}

// OREGON.CPP. The complete module orders Paint and Register separately.


void MainWindow::SetupFonts()
{
    HDC tempDC;
    tagLOGFONT logFont;
    tagTEXTMETRIC tm;

    // The two sizes use the same face and character set.
    logFont.lfHeight = 20;
    logFont.lfWidth = 16;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfWeight = 600;
    logFont.lfItalic = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = 0;
    logFont.lfOutPrecision = 6;
    logFont.lfClipPrecision = 0x80;
    logFont.lfQuality = 2;
    logFont.lfPitchAndFamily = 0x20;
    strncpy(logFont.lfFaceName, "MS Sans Serif", 31);
    Main::hFont = CreateFontIndirect(&logFont);
    logFont.lfHeight = 16;
    logFont.lfWidth = 10;
    logFont.lfWeight = 500;
    Main::hSmallFont = CreateFontIndirect(&logFont);

    tempDC = GetDC(hWnd);
    SelectObject(tempDC, Main::hFont);
    GetTextMetrics(tempDC, &tm);
    if (tm.tmHeight != 20)
        MessageBox(0,
                   OT_TEXT_FONT_WARNING,
                   "Font Error", 0x30);
    ReleaseDC(hWnd, tempDC);
}

// OREGON.CPP, lines 2064-2156.

// Read the initial settings once, before the title dialog opens.
// The toggle commands save subsequent changes to the same section.
// The text keys and fallback values below are those in the CD build.

void MainWindow::SetupGameConfig()
{
    char valStr[10];
    char section[] = "Game Configuration";
    HMENU hMenu;
    char menuStr[25];

    // The two timers have independent defaults.
    Main::simSpeed = GetPrivateProfileInt(section, "simulation speed", 4,
                                          Main::iniFileName);

    Main::huntTime = GetPrivateProfileInt(section, "hunt time", 60,
                                          Main::iniFileName);

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "Sound", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    strlwr(valStr);
    if (!strcmp(valStr, "on"))
        Main::soundOn = 1;
    else
        Main::soundOn = 0;

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "Music", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    strlwr(valStr);
    if (!strcmp(valStr, "on"))
        Main::musicOn = 1;
    else
        Main::musicOn = 0;

    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "List of Legends", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    if (!strcmp(valStr, "on")) {
        Main::enableLegends = 1;

        // Persist the default when this key was absent.
        WritePrivateProfileString(section, "List of Legends", valStr,
                                  Main::iniFileName);

    } else
        Main::enableLegends = 0;


    memset(valStr, 0, sizeof valStr);
    GetPrivateProfileString(section, "GraveSites", "on", valStr, sizeof valStr - 1,
                            Main::iniFileName);
    if (!strcmp(valStr, "on")) {
        Main::enableEpitaphs = 1;

        // The graves option uses the same case-sensitive comparison.
        WritePrivateProfileString(section, "GraveSites", valStr,
                                  Main::iniFileName);
    } else
        Main::enableEpitaphs = 0;

    // Synchronize the Game submenu with the saved options.

    hMenu = GetSubMenu(GetMenu(hWnd), 2);
    memset(menuStr, 0, sizeof menuStr);

    // The two sound options accept any capitalization of "on". The
    // other two string keys require the exact lower-case spelling.
    //
    // Key               Missing value     Visible effect when off
    // Sound             on                Sound unchecked
    // Music             on                Music unchecked
    // List of Legends   on                Clear List removed
    // GraveSites        on                No change to this menu
    //
    // Removing Clear List changes the positions of later commands.
    // Windows finds the remaining items by command ID.

    // Both Windows builds clear menuStr here. Neither reads it again.
    // The CD line table skips from the clear at 2125 to the first
    // check at 2143. It gives no text for the intervening lines.

    if (!Main::soundOn)
        CheckMenuItem(hMenu, IDM_SOUND, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, IDM_SOUND, MF_CHECKED);

    if (!Main::musicOn)
        CheckMenuItem(hMenu, IDM_MUSIC, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, IDM_MUSIC, MF_CHECKED);

    // When the list is disabled the player cannot clear it here.
    if (!Main::enableLegends)
        DeleteMenu(hMenu, IDM_CLEARLIST, MF_BYCOMMAND);
}

// OREGON.CPP, lines 2164-2240.

// ProcessGameMenu routes the two audio commands here through
// ToggleMusic and ToggleSound. Each caller has saved the new value
// before asking Windows to update the check mark.

void MainWindow::ToggleItem(int itemID, int insLoc)
{
    HMENU hMenu;

    // The Game menu is the third top-level item.

    hMenu = GetSubMenu(GetMenu(hWnd), 2);

    // The command ID determines which item Windows checks.
    // insLoc survives in the Win16 parameter list and in both calls.
    //
    // Caller        itemID       insLoc    Window notification
    // ToggleMusic   IDM_MUSIC       2      WM_USER + 106 or 107
    // ToggleSound   IDM_SOUND       3      WM_USER + 104 or 105
    //
    // The first message in each pair turns playback on. The second
    // turns it off. A minimized window receives neither notification,
    // but the saved value and menu check still change.

    // Neither Windows version reads insLoc. The Win16 line table
    // resumes at the check below. It cannot tell us whether an older
    // version once inserted an item by position.
    // Toggle the existing check independently of the audio device.

    if (GetMenuState(hMenu, itemID, MF_BYCOMMAND) & MF_CHECKED)
        CheckMenuItem(hMenu, itemID, MF_UNCHECKED);
    else
        CheckMenuItem(hMenu, itemID, MF_CHECKED);

    DrawMenuBar(hWnd);
}


// Notify the active dialog unless the main window is minimized.
// Always save the music preference, even if the dialog has closed.
void MainWindow::ToggleMusic()
{
    char setting[4];

    if (Main::musicOn) {
        strcpy(setting, "off");
        Main::musicOn = 0;
        if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 107, 0, 0);
    } else {
        strcpy(setting, "on");
        Main::musicOn = 1;
        if (IsWindow(Main::hNonModalDlg) && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 106, 0, 0);
    }
    WritePrivateProfileString("Game Configuration", "Music", setting, Main::iniFileName);

    ToggleItem(IDM_MUSIC, 2);
}

// Win16 passes a null sound name in two words. The notification
// lParam is a single 32-bit argument.
// Turning sound off also stops the wave file currently playing.
void MainWindow::ToggleSound()
{
    char setting[4];

    if (Main::soundOn) {
        strcpy(setting, "off");
        Main::soundOn = 0;
        if (Main::hNonModalDlg && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 105, 0, 0);
        sndPlaySound(0, 0);
    } else {
        strcpy(setting, "on");
        Main::soundOn = 1;
        if (Main::hNonModalDlg && !IsIconic(hWnd))
            PostMessage(Main::hNonModalDlg, WM_USER + 104, 0, 0);
    }
    WritePrivateProfileString("Game Configuration", "Sound", setting, Main::iniFileName);
    ToggleItem(IDM_SOUND, 3);
}

// OREGON.CPP. Win16 keeps the object pointer in the extra bytes
// reserved in MainWindow::Register. These helpers read and write
// the full far pointer at offset zero. The application supplies this
// address through the final argument to CreateWindow.

// OREGON.CPP, lines 2249-2256.
// Use the same slot when associating the window and forwarding messages.
inline Window *GetPointer(HWND hWnd)
{
    return (Window *)GetWindowLong(hWnd, 0);
}
inline void SetPointer(HWND hWnd, Window *pWindow)
{
    SetWindowLong(hWnd, 0, (long)pWindow);
}

// The first WM_CREATE supplies the pointer in its CREATESTRUCT.

Window *GetPointer(HWND hWnd);
void SetPointer(HWND hWnd, Window *pWindow);
int far pascal find_prev_wnd(HWND wnd, long lParam);

long far pascal WndProc(HWND hWnd, unsigned int iMessage, unsigned int wParam, long lParam)
{
    // Messages can arrive before Windows has attached the object.

    Window *pWindow = GetPointer(hWnd);

    if (!pWindow) {
        if (iMessage == WM_CREATE) {
            LPCREATESTRUCT lpcs;

            lpcs = (LPCREATESTRUCT)lParam;
            pWindow = (Window *)lpcs->lpCreateParams;

            SetPointer(hWnd, pWindow);
            return pWindow->LocalWndProc(iMessage, wParam, lParam);
        } else
            // Let Windows handle messages sent before WM_CREATE.
            return DefWindowProc(hWnd, iMessage, wParam, lParam);
    } else
        return pWindow->LocalWndProc(iMessage, wParam, lParam);

}

// A second copy looks for the top-level window owned by the previous
// instance. EnumWindows stops as soon as the callback returns FALSE.
// The callback cannot return the handle, so store it with its thunk.

// These two globals are recorded beside the callback in OREGON.CPP.
HWND prev_wnd;
WNDENUMPROC find_prev_wndi;

int far pascal find_prev_wnd(HWND wnd, long lParam)
{

    if (!GetParent(wnd) && GetWindowWord(wnd, GWW_HINSTANCE) == (HINSTANCE)lParam) {
        prev_wnd = wnd;
        return FALSE;
    }
    return TRUE;
}

// Windows passes the handle of an earlier instance only on Win16.
// If the user started the program twice, bring its active dialog
// to the front. Otherwise keep this instance running through the
// message loop until WM_QUIT.

// The application directory is needed for both help and CD playback.

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpszCmdLine, int nCmdShow)
{

    if (hPrevInstance) {
        find_prev_wndi = MakeProcInstance((FARPROC)find_prev_wnd, hInstance);
        EnumWindows(find_prev_wndi, (LPARAM)hPrevInstance);
        FreeProcInstance(find_prev_wndi);

        if (!prev_wnd)
            return 0;

        // A modal child may be in front of the main window.
        prev_wnd = GetLastActivePopup(prev_wnd);

        ShowWindow(prev_wnd, SW_SHOWNORMAL);
        SetActiveWindow(prev_wnd);
        return 0;
    }

    Main::hInstance = hInstance;
    Main::hPrevInstance = hPrevInstance;
    Main::nCmdShow = nCmdShow;

    GetModuleFileName(hInstance, exe_path, sizeof(exe_path));

    for (int i = strlen(exe_path); i > 0; --i) {
        if (exe_path[i] == '\\') {
            exe_path[i + 1] = '\0';
            break;
        }
    }

    // The automatic window object spans the message loop.
    // Its destructor runs before returning the exit status.
    MainWindow MainWnd;

    return Main::MessageLoop();
}
