// TRVDLG.CPP. Trail event and grave messages.
#define STRICT
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "../app/main.h"
#include "../app/gendlg.h"
#include "../app/application_messages.h"
#include "../audio/playback.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "graves.h"
#include "trail_event_dialog_runtime.h"
#include "trail_event_table.h"

#pragma intrinsic(memset, strcpy, strcat, strlen)
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")

enum EventControls {
    kOK = 300,
    kYes = 308,
    kNo = 309,
    kGuide = 314,
    kEventText = 0x12c1
};

struct EventDlgInfo {
    DIBObj yesUp;
    DIBObj yesDown;
    DIBObj noUp;
    DIBObj noDown;
    DIBObj okUp;
    DIBObj okDown;
    DIBObj guideUp;
    DIBObj guideDown;
    DIBObj image;
};

typedef char EventDlgInfoSizeCheck[sizeof(EventDlgInfo) == 0x168 ? 1 : -1];

static char eventDialog[] = "Event Dialog";
static char dirge[] = "dirge.mid";
HGLOBAL hSoundRes;
LPSTR sndRes;

BOOL CALLBACK GuideDlgProc(void*, UINT, WPARAM, LPARAM);
void InitEventDlg(HWND hDlg);
void PaintEventDlg(HWND hDlg);

#pragma optimize("s", off)
#pragma optimize("t", on)

inline void CGrave::GetName(char* buf) { strcpy(buf, name); }
inline void CGrave::GetEpitaph(char* buf) { strcpy(buf, epitaph); }

// TRVDLG.CPP (Win16 21:442b).
// The travel dialog selects an OK or Yes/No template, each with an optional Guide
// button. Opening the guide leaves the event pending until the player answers.
BOOL CALLBACK EventDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    RECT dlgRect;
    RECT rect;
    EventDlgInfo* dlgInfo;
    switch (iMsg)
    {
    case MM_MCINOTIFY:
        return FALSE;
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        InitEventDlg(hDlg);
        return FALSE;
    case WM_DESTROY:
        dlgInfo = (EventDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != NULL)
            delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        if (Main::musicOn != 0)
        {
            if (Main::cdROMversion != 0)
                CloseMCI();
            else
                CloseMidi();
        }
        // Stop asynchronous playback before releasing the sound buffer.
        if (Main::soundOn != 0)
            sndPlaySoundA(NULL, 0);
        if (hSoundRes != NULL)
            FreeResource(hSoundRes);
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc(eventDialog, &dlgRect);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);
    case WM_ERASEBKGND:
    {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, FALSE))
            FillRect(hDC, &rect, static_cast<HBRUSH>(Main::hBackBrush));
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:
    {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        SelectObject(hDC, Main::hSmallFont);
        return (BOOL)static_cast<HBRUSH>(Main::hBackBrush);
    }
    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        PaintEventDlg(hDlg);
        Main::working = 0;
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    case WM_DRAWITEM:
    {
        // dis identifies the button. DWL_USER points to its up and down bitmaps.
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (EventDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, static_cast<HPALETTE>(Main::hPal), FALSE);
        RealizePalette(dis->hDC);
        switch (dis->itemAction)
        {
        case ODA_DRAWENTIRE:
            switch (wParam)
            {
            case kOK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            case kYes:
                dlgInfo->yesUp.Display(dis->hDC);
                break;
            case kNo:
                dlgInfo->noUp.Display(dis->hDC);
                break;
            case kGuide:
                dlgInfo->guideUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED)
            {
                switch (wParam)
                {
                case kOK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                case kYes:
                    dlgInfo->yesDown.Display(dis->hDC);
                    break;
                case kNo:
                    dlgInfo->noDown.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->guideDown.Display(dis->hDC);
                    break;
                }
            }
            else
            {
                switch (wParam)
                {
                case kOK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                case kYes:
                    dlgInfo->yesUp.Display(dis->hDC);
                    break;
                case kNo:
                    dlgInfo->noUp.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->guideUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case kOK:
            if (CUserGame::usergame->PeopleCount() == 0)
                PostMessageA(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0);
            EndDialog(hDlg, 1);
            break;
        // Yes and No both return 1. The event reads the choice from CurrentEvent.
        case kYes:
            CurrentEvent::currentevent.answer = IDYES;
            EndDialog(hDlg, 1);
            break;
        case kNo:
            CurrentEvent::currentevent.answer = IDNO;
            EndDialog(hDlg, 1);
            break;
        case kGuide:
            DialogBoxParamA(static_cast<HINSTANCE>(Main::hSuppInst), MAKEINTRESOURCE(250), hDlg,
                            (DLGPROC)GuideDlgProc,
                            CurrentEvent::currentevent.guidebookpage);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// Use the saved screen position or center the dialog over the travel
// window. Each event gets its own height, even at a saved position.
void InitEventDlg(HWND hDlg)
{
    char text[150];
    RECT newRect;
    RECT parentRect;
    POINT centerPt;
    RECT dlgRect;
    RECT ctlRect;

    int dlgXUnit, dlgYUnit;
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);

    GetWindowRect(hDlg, &dlgRect);
    if (!GetLastDlgLoc(eventDialog, &newRect)) {
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left +
            (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top +
            (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);
    } else {
        SetWindowPos(
            hDlg,
            0,
            newRect.left,
            newRect.top,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);
    }

    MapDlgControl(hDlg, kEventText, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kOK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kGuide, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kYes, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kNo, dlgXUnit, dlgYUnit);

    // Long loss reports add 16 pixels per line. Keep OK at the bottom and
    // extend the text box to five pixels above it.
    if (CurrentEvent::currentevent.extralines > 0) {
        GetWindowRect(hDlg, &dlgRect);
        dlgRect.bottom += CurrentEvent::currentevent.extralines * 16;
        SetWindowPos(
            hDlg,
            0,
            dlgRect.left,
            dlgRect.top,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        GetClientRect(hDlg, &dlgRect);
        GetWindowRect(GetDlgItem(hDlg, kOK), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);

        int btnHeight = ctlRect.bottom - ctlRect.top;
        ctlRect.top = (dlgRect.bottom - dlgRect.top) - btnHeight - 10;
        ctlRect.bottom = ctlRect.top + btnHeight;
        SetWindowPos(
            GetDlgItem(hDlg, kOK),
            0,
            ctlRect.left,
            ctlRect.top,
            ctlRect.right - ctlRect.left,
            ctlRect.bottom - ctlRect.top,
            SWP_NOZORDER);

        GetWindowRect(GetDlgItem(hDlg, kEventText), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);
        ctlRect.bottom = (dlgRect.bottom - dlgRect.top) - btnHeight - 15;
        SetWindowPos(
            GetDlgItem(hDlg, kEventText),
            0,
            ctlRect.left,
            ctlRect.top,
            ctlRect.right - ctlRect.left,
            ctlRect.bottom - ctlRect.top,
            SWP_NOZORDER);
    }

    LoadStringA(
        (HINSTANCE)Main::hInstance,
        CurrentEvent::currentevent.eventnamestring,
        text,
        sizeof text);
    SetWindowTextA(hDlg, text);
    SetWindowTextA(GetDlgItem(hDlg, kEventText), CurrentEvent::currentevent.summary);

    EventDlgInfo* dlgInfo = new EventDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", 0);
        PostQuitMessage(0);
    }

    dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
    dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
    dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
    dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->guideUp.LoadRes(Main::hInstance, 0x2836);
    dlgInfo->guideDown.LoadRes(Main::hInstance, 0x2837);
    if (CurrentEvent::currentevent.eventID == kPartyDeathEvent) {
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c3);
    } else {
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c0);
    }

    // The EXE resource sets the image rectangle. Zero dimensions preserve
    // that placement when loading the event artwork from the support DLL.
    dlgInfo->image.LoadDIB(
        Main::hSuppInst,
        (unsigned short)CurrentEvent::currentevent.bigbmp, 0, 0, 0, 0);

    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, kOK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, kGuide, dlgInfo->guideUp.width, dlgInfo->guideUp.height);
    ResizeControl(hDlg, kYes, dlgInfo->yesUp.width, dlgInfo->yesUp.height);
    ResizeControl(hDlg, kNo, dlgInfo->noUp.width, dlgInfo->noUp.height);

    // midiID enables music. The event selects the tune, and a digital sound
    // can play only when this branch is skipped.
    if (Main::musicOn && CurrentEvent::currentevent.midiID) {
        if (Main::cdROMversion != 0) {
            CloseMCI();
            hSoundRes = 0;
            if (CurrentEvent::currentevent.eventID == kPartyDeathEvent) {
                LoadStringA((HINSTANCE)Main::hInstance, 0x4ba, text, 0x13);
            } else {
                LoadStringA((HINSTANCE)Main::hInstance, 0x4bb, text, 0x13);
            }
            OpenMCI(hDlg, text);
            PlayMCI();
        } else {
            CloseMidi();
            hSoundRes = 0;
            if (CurrentEvent::currentevent.eventID == kPartyDeathEvent) {
                OpenMidi(hDlg, dirge);
            } else {
                OpenMidi(hDlg, "bury.mid");
            }
            PlayMidi(0);
        }
    } else if (Main::soundOn && CurrentEvent::currentevent.digiID) {
        sndPlaySoundA(0, 0);
        hSoundRes = LoadResource(
            (HINSTANCE)Main::hInstance,
            FindResourceA(
                (HINSTANCE)Main::hInstance,
                (LPCSTR)CurrentEvent::currentevent.digiID,
                RT_RCDATA));
        if (hSoundRes != 0) {
            sndRes = (LPSTR)LockResource(hSoundRes);
            sndPlaySoundA(sndRes, SND_ASYNC | SND_MEMORY);
        }
    } else {
        hSoundRes = 0;
    }

    SetFocus(GetDlgItem(hDlg, kOK));
    SendMessageA(hDlg, DM_SETDEFID, kOK, 0);
}

// For a gravesite, draw the inscription twice, one pixel apart, to give it a shadow.
void PaintEventDlg(HWND hDlg)
{
    HDC hDC;
    PAINTSTRUCT ps;
    char text[100];
    RECT rect;
    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, static_cast<HPALETTE>(Main::hPal), FALSE);
    UnrealizeObject(static_cast<HPALETTE>(Main::hPal));
    RealizePalette(hDC);
    EventDlgInfo* dlgInfo = (EventDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
    dlgInfo->image.Display(hDC);
    if (CurrentEvent::currentevent.eventID == kGraveSiteEvent)
    {
        memset(text, 0, sizeof(text));
        strcpy(text, OT_TEXT_EPITAPH);
        CGrave::grave->GetName(text + strlen(text));
        strcat(text, "\n\n");
        CGrave::grave->GetEpitaph(text + strlen(text));
        rect.top = 40;
        rect.left = 85;
        rect.bottom = 170;
        rect.right = 210;
        SetBkMode(hDC, TRANSPARENT);
        SelectObject(hDC, Main::hSmallFont);
        SetTextColor(hDC, RGB(128, 128, 0));
        DrawTextA(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
        --rect.left;
        --rect.top;
        SetTextColor(hDC, RGB(0, 0, 0));
        DrawTextA(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
    }
    EndPaint(hDlg, &ps);
}

#pragma optimize("", on)
