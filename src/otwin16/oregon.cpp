// OREGON.CPP. Preferences, hunt results, save prompt and message loop.
#ifdef OTWIN_GROUPED
#include "module.h"
#include "app/app_state.h"
#include "app/splash.h"
#include "app/identity.h"
#include "app/display_mode.h"
#include "app/playback_commands.h"
#include "app/midi_device.h"
#include "app/playback_status.h"
// Display settings precede the media path and playback state in DGROUP.

#include "app/display_state.inl"
#include "app/main_audio.inl"
#endif
#include "window.h"
#include "hunting.h"
#include "otctrl.h"
#include "gamevars.h"
#include "usermsg.h"
#include "trail/messages.h"
#include <stdlib.h>
#include <string.h>
#include "midi.h"
#ifdef OTWIN_GROUPED
#include "trail/route.h"
// The main window creates the game data before entering the message
// loop and releases it in its destructor. The state survives a change
// of screen, so the travel and hunting dialogs can both update the
// same food supply and party record.
#include "eventapi.h"
#endif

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
#if __BORLANDC__ >= 0x500
        // Keep separate CheckDlgButton calls in Borland 5.
        if (curSimSpeed >= 8) {
            CheckDlgButton(hDlg, RBTN_SIMSPEED_8, TRUE);
        } else {
            if (curSimSpeed >= 4)
                CheckDlgButton(hDlg, RBTN_SIMSPEED_4, TRUE);
            else
                CheckDlgButton(hDlg, RBTN_SIMSPEED_2, TRUE);
        }
#else
        if (curSimSpeed >= 8)
            CheckDlgButton(hDlg, RBTN_SIMSPEED_8, TRUE);
        else if (curSimSpeed >= 4)
            CheckDlgButton(hDlg, RBTN_SIMSPEED_4, TRUE);
        else
            CheckDlgButton(hDlg, RBTN_SIMSPEED_2, TRUE);
#endif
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
#pragma option -3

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
#if __BORLANDC__ >= 0x500
        // Keep separate CheckDlgButton calls in Borland 5.
        if (curHuntTime >= 120) {
            CheckDlgButton(hDlg, RBTN_HUNTTIME_120, TRUE);
            return TRUE;
        }
        if (curHuntTime >= 60) {
            CheckDlgButton(hDlg, RBTN_HUNTTIME_60, TRUE);
        } else {
            if (curHuntTime >= 40)
                CheckDlgButton(hDlg, RBTN_HUNTTIME_40, TRUE);
            else
                CheckDlgButton(hDlg, RBTN_HUNTTIME_20, TRUE);
        }
#else
        if (curHuntTime >= 120)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_120, TRUE);
        else if (curHuntTime >= 60)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_60, TRUE);
        else if (curHuntTime >= 40)
            CheckDlgButton(hDlg, RBTN_HUNTTIME_40, TRUE);
        else
            CheckDlgButton(hDlg, RBTN_HUNTTIME_20, TRUE);
#endif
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
typedef char HuntResultsDlgSize[sizeof(HuntResultsDlgInfo) == 60 ? 1 : -1];
void PaintHuntResultsDlg(HWND hDlg, HuntResultsInfo *hr);
#if __BORLANDC__ >= 0x500
// Borland 5 needs 286 mode with optimization disabled to keep separate
// constructor results on success and allocation failure.
#pragma option -2 -Od
#endif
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
#if __BORLANDC__ == 0x410
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
#else
        // BC5 rejects an initializer that the next case can bypass.
        DRAWITEMSTRUCT *dis;
        dis = (LPDRAWITEMSTRUCT)lParam;
#endif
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

// The painter uses unoptimized 286 instructions for its string operations.
#if __BORLANDC__ == 0x410
#pragma option -2
#endif
#pragma option -O-

// Compute the offset before pushing the segment of this far pointer.
#define TEXT_END(buf) ((signed char *)(long)((buf) + strlen(buf)))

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
        LoadString(Main::hInstance, theString, TEXT_END(text),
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
            LoadString(Main::hInstance, kNoRoom, TEXT_END(text),
                       sizeof text - strlen(text));
        else {
            memset(numStr, 0, sizeof numStr);
            itoa(hr->poundsAccumulated, numStr, 10);
            if (hr->poundsAccumulated == 1)
                theString = kPoundInWagon;
            else
                theString = kPoundsInWagon;
            LoadString(Main::hInstance, kRoomFor, TEXT_END(text),
                       sizeof text - strlen(text));
            strcat(text, numStr);
            LoadString(Main::hInstance, theString, TEXT_END(text),
                       sizeof text - strlen(text));
        }
    } else if (hr->poundsShot > hr->poundsAccumulated) {
        // Carrying capacity limited the amount brought back from the hunt.
        memset(numStr, 0, sizeof numStr);
        itoa(hr->poundsAccumulated, numStr, 10);
        LoadString(Main::hInstance, kCarryOnly, TEXT_END(text),
                   sizeof text - strlen(text));
        strcat(text, numStr);
        LoadString(Main::hInstance, kPoundsCarried, TEXT_END(text),
                   sizeof text - strlen(text));
        if (Game::usergame->PeopleCount() > 1)
            LoadString(Main::hInstance, kWithParty, TEXT_END(text),
                       sizeof text - strlen(text));
        else
            LoadString(Main::hInstance, kOnYourOwn, TEXT_END(text),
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

        LoadString(Main::hInstance, theString, TEXT_END(text),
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
typedef char MessageSize[sizeof(MSG) == 18 ? 1 : -1];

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
        if (Game::usergame->PeopleCount() > 1)
            Messages::usermessage.FillInMessage(kNoMeatParty);
        else
            Messages::usermessage.FillInMessage(kNoMeatAlone);
    } else if (hr->poundsAccumulated == hr->poundsShot) {
        // One weight suffices when none of the meat was lost.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsAccumulated, text1, 10);
        if (hr->poundsAccumulated == 1)
            theString = POUND;
        else
            theString = POUNDS;
        LoadString(Main::hInstance, theString, TEXT_END(text1),
                   sizeof text1 - strlen(text1));
        Messages::usermessage.SetSupply(text1);
        Messages::usermessage.FillInMessage(kAllMeatLoaded);
#if __BORLANDC__ >= 0x500
        // BC5 otherwise shares the exit with the partial-load messages.
        return;
#endif
    } else if (hr->poundsAccumulated == hr->poundsCarriedBack) {
        // The hunters carried less than they shot, but the whole load fit.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, TEXT_END(text1),
                   sizeof text1 - strlen(text1));
        Messages::usermessage.SetSupply(text1);
        memset(text2, 0, sizeof text2);
        itoa(hr->poundsAccumulated, text2, 10);
        LoadString(Main::hInstance, POUNDS, TEXT_END(text2),
                   sizeof text2 - strlen(text2));
        Messages::usermessage.SetEntity(text2);
        if (Game::usergame->PeopleCount() > 1)
            Messages::usermessage.FillInMessage(kCarryLimitParty);
        else
            Messages::usermessage.FillInMessage(kCarryLimitAlone);
    } else if (hr->poundsAccumulated > 0) {
        // The wagon held only part of the load.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, TEXT_END(text1),
                   sizeof text1 - strlen(text1));
        Messages::usermessage.SetSupply(text1);
        memset(text2, 0, sizeof text2);
        if (hr->poundsAccumulated == 1)
            theString = POUND;
        else
            theString = POUNDS;
        itoa(hr->poundsAccumulated, text2, 10);
        LoadString(Main::hInstance, theString, TEXT_END(text2),
                   sizeof text2 - strlen(text2));
        Messages::usermessage.SetEntity(text2);
        if (Game::usergame->PeopleCount() > 1)
            Messages::usermessage.FillInMessage(kSomeRoomParty);
        else
            Messages::usermessage.FillInMessage(kSomeRoomAlone);
    } else {
        // There was no room for any of the meat.
        memset(text1, 0, sizeof text1);
        itoa(hr->poundsShot, text1, 10);
        LoadString(Main::hInstance, POUNDS, TEXT_END(text1),
                   sizeof text1 - strlen(text1));
        Messages::usermessage.SetSupply(text1);
        Messages::usermessage.FillInMessage(kWagonFull);
    }

}
