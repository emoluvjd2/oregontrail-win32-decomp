// TRAVEL.CPP. Travel commands, messages and dialog setup.
#define WIN32_LEAN_AND_MEAN
#include "../app/main.h"
#include "../app/window_rect.h"
#include "../audio/playback.h"
#include "../app/gendlg.h"
#include "../constant.h"
#include "travel.h"
#include "landmark.h"
#include "../app/application_messages.h"
#include "trail_journal_state.h"
#include <string.h>
#include "usergame.h"
#include "trail_event_dialog_runtime.h"
#include "../audio/mci_device.h"
#include "../app/video_mode.h"

// Static labels in the travel dialog (resource 216).
const int ID_DISTANCE_HEADING = 4202;
const int ID_WAGON_HEADING = 4203;

const int kGraveMarkerEvent = 12;
const int kLowFoodPounds = 100;
const int kTravelMargin = 10;

// Consecutive resources supply the dialog caption and the first reason
// the party cannot hunt at this point on the trail.
enum HuntNotice {
    kHuntTitle = 980, kAtLandmark, kTooLate, kHeavyRain,
    kHeavySnow, kHail, kDustStorm, kFog
};

void PaintTravelDlg(HWND hDlg);
void DrawBtn(HWND hDlg, LPDRAWITEMSTRUCT dis, UINT id);

static char kTravelAllocationError[] = OT_TEXT_TRAVEL_ALLOC;

void InitTravelDlg(HWND hDlg);

int ProcessTrvCommand(HWND hDlg, WPARAM wParam, LPARAM lParam);

struct HWND__;
int __stdcall EventDlgProc(HWND__*, unsigned int, unsigned int, long);

static inline void SetTravelCursor(BOOL busy)
{
    Main::working = busy;
    SetCursor(LoadCursor(NULL, busy ? IDC_WAIT : IDC_ARROW));
}

// TRAVEL.CPP (Win16 26:3f9c).
BOOL CALLBACK TravelDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    // Closing an event dialog should only restart a party that was moving.
    int oldSimState;

    switch (iMsg)
    {
    case MM_MCINOTIFY:
        if (wParam == MCI_NOTIFY_SUCCESSFUL &&
            (unsigned long)lParam == MciChannel::midi_open.wDeviceID &&
            Main::cdROMversion != 0 && SoundState::midi_playing &&
            Main::musicOn)
        {
            CloseMCI();
            PlayMidi(0);
        }
        return 1;

    case WM_INITDIALOG:
        SetTravelCursor(TRUE);
        Main::hNonModalDlg = hDlg;
        HideCaret(0);
        Main::hAccelerators = 0;
        InitTravelDlg(hDlg);
        break;

    case WM_DESTROY:
        CloseMidi();
        if (Main::cdROMversion != 0)
        {
            CloseMCI();
        }
        if (IsWindow(Main::hNonModalChild1))
        {
            DestroyWindow(Main::hNonModalChild1);
        }
        if (IsWindow(Main::hNonModalChild2))
        {
            DestroyWindow(Main::hNonModalChild2);
        }
        TravelClass::traveling->Cleanup();
        if (TravelClass::traveling != 0)
        {
            delete TravelClass::traveling;
        }
        Main::hAccelerators =
            LoadAcceleratorsA(Main::hInstance, "OTHOTKEYS");
        return 1;

    case WM_SETCURSOR:
        if (Main::working != 0)
        {
            SetCursor(LoadCursorA(0, IDC_WAIT));
            return 1;
        }
        // The Win32 game retained its Win16 unsigned low-word comparison.
        if (LOWORD(lParam) == HTERROR && HIWORD(lParam) == WM_LBUTTONDOWN)
        {
            MessageBeep(0);
        handled:
            return 1;
        }
        if (GetClassLongA((HWND)wParam, GCL_HCURSOR))
        {
            SetCursor((HCURSOR)GetClassLongA((HWND)wParam, GCL_HCURSOR));
            return 1;
        }
        break;

    case WM_ERASEBKGND:
        goto handled;

    case WM_CTLCOLORSTATIC:
    {
        HDC dc = (HDC)wParam;
        SelectPalette(dc, Main::hPal, 0);
        RealizePalette(dc);
        SetBkMode(dc, TRANSPARENT);
        switch (GetWindowLongA((HWND)lParam, GWL_ID))
        {
        case ID_DATE:
        case ID_DISTANCE_HEADING:
        case ID_WAGON_HEADING:
            SelectObject(dc, Main::hFont);
            break;
        case ID_FOOD:
        {
            if (CUserGame::usergame->GetTotalFood() < kLowFoodPounds)
            {
                SetTextColor(dc, RGB(255, 0, 0));
                SelectObject(dc, Main::hFont);
            }
            else
            {
                SetTextColor(dc, 0);
                SelectObject(dc, Main::hSmallFont);
            }
            break;
        }
        case ID_HEALTH:
            if (CUserGame::usergame->GetGroupHealthID() == verypoorhealth)
            {
                SetTextColor(dc, RGB(255, 0, 0));
                SelectObject(dc, Main::hFont);
            }
            else
            {
                SetTextColor(dc, 0);
                SelectObject(dc, Main::hSmallFont);
            }
            break;
        case ID_WEIGHT:
            if (CUserGame::usergame->GetWagonWeight() > overweight)
            {
                SetTextColor(dc, RGB(255, 0, 0));
                SelectObject(dc, Main::hFont);
            }
            else
            {
                SetTextColor(dc, 0);
                SelectObject(dc, Main::hSmallFont);
            }
            break;
        case ID_WAGON_STATE:
            if (TravelClass::traveling->simState == simstopped)
            {
                SetTextColor(dc, 0);
                SelectObject(dc, Main::hFont);
            }
            else
            {
                SetTextColor(dc, 0);
                SelectObject(dc, Main::hSmallFont);
            }
            break;
        default:
            SelectObject(dc, Main::hSmallFont);
            break;
        }
        return (BOOL)Main::hBackBrush;
    }

    case WM_PAINT:
        SetTravelCursor(TRUE);
        PaintTravelDlg(hDlg);
        SetTravelCursor(FALSE);
        return 1;

    case WM_DRAWITEM:
        DrawBtn(hDlg, (LPDRAWITEMSTRUCT)lParam, wParam);
        return 1;

    case WM_TIMER:
        TravelClass::traveling->CycleColors();
        if (TravelClass::traveling->simState == simmoving)
        {
            TravelClass::traveling->Update(hDlg);
            TravelClass::traveling->Animate(hDlg);
        }
        ++TravelClass::traveling->tics;
        return 1;

    case WM_ACTIVATE:
        if (static_cast<short>(wParam) == 0)
        {
            TravelClass::traveling->Stop(hDlg);
        }
        return 1;

    case WM_COMMAND:
    {
        if (static_cast<short>(wParam) == ID_JOURNAL)
        {
            int notification = HIWORD(wParam);
            if (notification != EN_SETFOCUS && notification != EN_KILLFOCUS &&
                notification != EN_MAXTEXT && notification != EN_JOURNAL_MODIFIED)
                break;
        }
        return ProcessTrvCommand(hDlg, wParam, lParam);
    }

    case OTM_TRAIL_EVENT:
    {
        // Skip the grave marker when the player has disabled epitaphs.
        if (CurrentEvent::currentevent.eventID == kGraveMarkerEvent && !Main::enableEpitaphs)
            return 1;
        {
            oldSimState = TravelClass::traveling->simState;
            if (CurrentEvent::currentevent.eventID > 0)
            {
                TravelClass::traveling->Suspend(hDlg);
                TravelClass::traveling->eventInProgress = 1;
                TravelClass::traveling->UpdateConditions(hDlg);
                TravelClass::traveling->DisplayOxBoxCondition(hDlg);
                if (!TravelClass::traveling->checkOutcome || CurrentEvent::currentevent.answer <= 0)
                {
                    int resource;
                    if (CurrentEvent::currentevent.answer == kAskYesNo)
                        resource = CurrentEvent::currentevent.guidebookpage <= kNoGuidePage
                            ? DLG_EVENT_YESNO : DLG_EVENT_YESNO_GUIDE;
                    else
                        resource = CurrentEvent::currentevent.guidebookpage <= kNoGuidePage
                            ? DLG_EVENT_OK : DLG_EVENT_OK_GUIDE;
                    ShowModalDialog(
                        Main::hInstance, hDlg,
                        (void*)EventDlgProc, (const char*)resource, -1);
                    if (CurrentEvent::currentevent.answer > 0)
                    {
                        TravelClass::traveling->checkOutcome = 1;
                    }
                    else
                    {
                        TravelClass::traveling->checkOutcome = 0;
                    }
                }
                else
                {
                    OTMessageBox(hDlg, CurrentEvent::currentevent.summary, "", 0);
                    TravelClass::traveling->checkOutcome = 0;
                }
                if (CUserGame::usergame->GetWagonCondition() == 0)
                    TravelClass::traveling->eventInProgress = 0;
                if (!TravelClass::atLandmark && oldSimState == simmoving)
                {
                    TravelClass::traveling->Continue(hDlg);
                }
                else if (TravelClass::atLandmark && oldSimState == simmoving)
                {
                    TravelClass::traveling->simState = simmoving;
                }
                if (*CurrentEvent::currentevent.logsummary)
                    TravelClass::traveling->trailLog->AddEntry(
                            const_cast<char*>(CurrentEvent::currentevent.logsummary));
            }
        }
        return 1;
    }

    case OTM_PAUSE_AUDIO:
        if (SoundState::midi_playing)
            CloseMidi();
        if (Main::cdROMversion)
            CloseMCI();

        // Fall through to pause travel after closing the audio devices.
    case OTM_PAUSE:
        if (TravelClass::traveling->wagonState == rivercrossing)
        {
            KillTimer(hDlg, TravelClass::traveling->hTimer);
        }
        else
        {
            TravelClass::traveling->Stop(hDlg);
        }
        return 1;

    case OTM_RESTART_TIMER:
        if (IsWindowVisible(hDlg))
        {
            TravelClass::traveling->SetTunes(hDlg);
            TravelClass::traveling->hTimer = SetTimer(hDlg, kTravelTimer, kTravelTickMs, 0);
            TravelClass::traveling->Resume(hDlg);
        }
        break;

    case OTM_SIM_SPEED:
        TravelClass::traveling->ticsPerHalfDay = Main::simSpeed * kHalfDayMs / kTravelTickMs;
        return 1;

    case OTM_CLOSE_AUDIO:
        CloseMidi();
        if (Main::cdROMversion)
            CloseMCI();
        return 1;

    case OTM_RESUME:
        TravelClass::traveling->Resume(hDlg);
        break;

    case OTM_SHOW_DEATH:
        PostMessageA(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0);
        return 1;

    default:
        break;
    }
    return FALSE;
}

// TRAVEL.CPP, lines 2226-2249.
// Only a selection change can draw the pressed image. On release or
// a full repaint, choose the disabled or normal image.
void DrawBtn(HWND hDlg, LPDRAWITEMSTRUCT dis, UINT id)
{
    SelectPalette(dis->hDC, Main::hPal, 0);
    RealizePalette(dis->hDC);

    switch (dis->itemAction) {
    case ODA_DRAWENTIRE:
        if (dis->itemState & ODS_DISABLED) {
            TravelClass::traveling->DrawBtnDim(dis->hDC, id);
        } else {
            TravelClass::traveling->DrawBtnUp(dis->hDC, id);
        }
        break;

    case ODA_SELECT:
        if (dis->itemState & ODS_SELECTED) {
            TravelClass::traveling->DrawBtnDown(dis->hDC, id);
            break;
        }
        if (dis->itemState & ODS_DISABLED) {
            TravelClass::traveling->DrawBtnDim(dis->hDC, id);
        } else {
            TravelClass::traveling->DrawBtnUp(dis->hDC, id);
        }
        break;
    }
}

// Leave a ten-pixel margin inside the parent and scale the controls
// from dialog units before the travel scene is initialized.
void InitTravelDlg(HWND dialog)
{
    int i;
    RECT client_rect;

    GetClientRect(GetParent(dialog), &client_rect);
    int unit_width = LOWORD(GetDialogBaseUnits());
    int unit_height = HIWORD(GetDialogBaseUnits());
    POINT pt;
    pt.x = client_rect.left + kTravelMargin;
    pt.y = client_rect.top + kTravelMargin;
    SetWindowPos(dialog, 0, pt.x, pt.y, Width(client_rect) - 2 * kTravelMargin,
                 Height(client_rect) - 2 * kTravelMargin, SWP_NOZORDER);

    GetClientRect(dialog, &client_rect);
    // The range starts one ID before the date field. Map the button row separately.
    for (i = ID_DATE - 1; i <= ID_WAGON_STATE; ++i)
        MapDlgControl(dialog, i, unit_width, unit_height);
    for (i = ID_CONTINUE; i <= ID_HUNT; ++i)
        MapDlgControl(dialog, i, unit_width, unit_height);
    if (!(TravelClass::traveling = new TravelClass)) {
        MessageBoxA(dialog, kTravelAllocationError, "", MB_OK);
        return;
    }
    TravelClass::traveling->Init(Main::hInstance, dialog);
}

TravelClass::TravelClass()
{
}

// Realize the palette before painting the travel scene and its controls.
void PaintTravelDlg(HWND window)
{
    RECT update_rect;
    PAINTSTRUCT paint;

    if (GetUpdateRect(window, &update_rect, 0) != 0) {
        HDC dc = BeginPaint(window, &paint);
        SelectPalette(dc, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(dc);
        TravelClass::traveling->Display(window, dc);
        EndPaint(window, &paint);
    }
}

static inline void ContinueAfterAction(HWND hDlg, SimState oldSimState)
{
    if (oldSimState == simmoving &&
        (!TravelClass::atLandmark || CUserGame::usergame->GetWagonCondition()))
    {
        TravelClass::traveling->Continue(hDlg);
    }
}

// Ignore travel commands while choosing or animating a river crossing.
// Otherwise save the travel state before suspending the simulation so a
// modal action can resume a moving party without restarting a stopped one.
int ProcessTrvCommand(HWND hDlg, WPARAM wParam, LPARAM lParam)
{
    SimState oldSimState;

    if (TravelClass::traveling->wagonState == rivercrossing ||
        TravelClass::traveling->wagonState == setuprivercrossing)
        return 0;
    oldSimState = TravelClass::traveling->simState;
    TravelClass::traveling->Suspend(hDlg);
    if (Main::cdROMversion) {
        if (SoundState::mci_playing) {
            CloseMCI();
        }
    } else {
        CloseMidi();
    }
    switch ((int)LOWORD(wParam))
    {
    case ID_CONTINUE:
        Main::newGameData = 1;
        TravelClass::traveling->Continue(hDlg);
        break;

    case ID_TIMEOUT:
        TravelClass::traveling->Stop(hDlg);
        break;

    case ID_DROP:
        TravelClass::traveling->DoDrop(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_GUIDE:
        TravelClass::traveling->DoGuideBook(hDlg, CLandmark::landmark->GuideBookPage());
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_STATUS:
        if (IsWindow(Main::hNonModalChild2) == 0)
        {
            TravelClass::traveling->Stop(hDlg);
            TravelClass::traveling->DoStatus(hDlg);
        }
        break;

    case ID_FILLING:
    case ID_MEAGER:
    case ID_BARE_BONES:
        TravelClass::traveling->DoRations(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_STORE:
        if (TravelClass::atLandmark != 0 &&
            CLandmark::landmark->GetStoreBmpID() != 0)
        {
            PostMessageA(GetParent(hDlg), OTM_SHOW_STORE, 0, 0);
        }
        else
        {
            OTMessageBox(hDlg, OT_TEXT_NO_STORE, "Store", 0);
        }
        break;

    case ID_TRADE:
        TravelClass::traveling->DoTrade(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_TALK:
        TravelClass::traveling->DoTalk(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_REST:
        TravelClass::traveling->DoRest(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_STEADY:
    case ID_STRENUOUS:
    case ID_GRUELING:
        TravelClass::traveling->DoPace(hDlg);
        ContinueAfterAction(hDlg, oldSimState);
        break;

    case ID_HUNT: {
        char text[80];
        char header[10];
        int cantHunt = 1;

        memset(text, 0, sizeof(text));
        LoadStringA(Main::hInstance, kHuntTitle, header, sizeof(header) - 1);
        // Show only the first reason the party cannot hunt. The time-of-day
        // restriction applies only in 256-color mode.
        if (TravelClass::atLandmark) {
            LoadStringA(Main::hInstance, kAtLandmark, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (ScreenMode::video_256 && TravelClass::traveling->timeOfDay >= sunset) {
            LoadStringA(Main::hInstance, kTooLate, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (CUserGame::usergame->GetWeather() == veryrainy ||
                   CUserGame::usergame->GetWeather() == thunderstorm) {
            LoadStringA(Main::hInstance, kHeavyRain, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (CUserGame::usergame->GetWeather() == verysnowy ||
                   CUserGame::usergame->GetWeather() == blizzard) {
            LoadStringA(Main::hInstance, kHeavySnow, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (CUserGame::usergame->GetWeather() == hail) {
            LoadStringA(Main::hInstance, kHail, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (CUserGame::usergame->GetWeather() == duststorm) {
            LoadStringA(Main::hInstance, kDustStorm, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else if (CUserGame::usergame->GetWeather() == fog) {
            LoadStringA(Main::hInstance, kFog, text, sizeof(text) - 1);
            OTMessageBox(hDlg, text, header, 0);
        } else {
            cantHunt = 0;
        }
        if (cantHunt) {
            if (oldSimState == simmoving)
                TravelClass::traveling->Continue(hDlg);
        } else {
            // Queue the hunt, then finish the day before the parent opens it.
            // The one-day delay makes ANewDay skip mileage for this turn.
            PostMessageA(GetParent(hDlg), OTM_START_HUNT, 0, 0);
            TravelClass::traveling->Stop(hDlg);
            CUserGame::usergame->DowngradeWagonCondition(delayed, 1);
            CUserGame::usergame->ANewDay(
                (TravelClass::traveling->travelTics * 100) / TravelClass::traveling->travelTicsPerDay);
            TravelClass::traveling->travelTics = 1;
            TravelClass::traveling->tics = TravelClass::traveling->travelTics;
        }
        break;
    }
    // Focus stops travel. The main window enters edit mode using the low
    // word of the journal control handle passed in lParam.
    case ID_JOURNAL:
        switch ((int)HIWORD(wParam)) {
        case EN_SETFOCUS:
            TravelClass::traveling->Stop(hDlg);
            PostMessageA(GetParent(hDlg), OTM_JOURNAL_SETFOCUS, LOWORD(lParam), 0);
            break;
        case EN_KILLFOCUS:
            TravelClass::traveling->trailLog->ResetCaret();
            PostMessageA(GetParent(hDlg), OTM_JOURNAL_KILLFOCUS, 0, 0);
            break;
        case EN_JOURNAL_MODIFIED:
            TravelClass::traveling->trailLog->ResetCaret();
            break;
        case EN_MAXTEXT:
            TravelClass::traveling->trailLog->HandleOverflow();
            break;
        }
        break;
    }

    return 0;
}
