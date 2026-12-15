#include <windows.h>
#include "../audio/playback.h"
#include "gendlg.h"
#include <mmsystem.h>
#include "../trail/landmark.h"
#include "main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "../trail/usergame.h"

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(linker, "/include:_exit")
#pragma comment(linker, "/include:__exit")
#pragma comment(linker, "/include:__ismbblead")

#include "../trail/trail_map_composite.h"

#include "../trail/travel.h"
#include "../trail/trail_display_windows.h"

#include "../trail/trail_event_dialog_runtime.h"
// 0042d460
//
// Preserve an explicit stop. Otherwise suspend travel while a dialog is
// open. The CD version calls StopMidi even if travel was already stopped.
#pragma optimize("s", off)
#pragma optimize("t", on)
void TravelClass::Suspend(HWND)
{
    if (simState != simstopped) {
        simState = simsuspended;
    }

    if (Main::cdROMversion != 0) {
        StopMidi();
    }
}
#pragma optimize("", on)

// 0042d000
//
// Continue takes this path when the party is resting at a landmark.
// Restart the simulation without changing the wagon's resting condition.
#pragma optimize("s", off)
#pragma optimize("t", on)
int TravelClass::RestAtLandmark(void* owner_window)
{
    simState = simmoving;
    SetButtons(owner_window, 1);
    return 0;
}
#pragma optimize("", on)

// 0042d080
//
// River setup and the crossing itself disable the ordinary trail actions.
// Each group updates only the button for the current ration or pace.
// EnableButton ignores repaint and calls EnableWindow only on a change.
#pragma optimize("s", off)
#pragma optimize("t", on)

void TravelClass::SetButtons(
    void* owner_window,
    int repaint)
{
    if (wagonState != rivercrossing && wagonState != setuprivercrossing) {
        EnableButton(
            GetDlgItem(owner_window, ID_DROP), 1, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_STATUS), 1, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_GUIDE), 1, repaint);

        if (CUserGame::usergame->GetRations() == 0) {
            EnableButton(
                GetDlgItem(owner_window, ID_FILLING), 1, repaint);
        } else if (CUserGame::usergame->GetRations() == 1) {
            EnableButton(
                GetDlgItem(owner_window, ID_MEAGER), 1, repaint);
        } else {
            EnableButton(
                GetDlgItem(owner_window, ID_BARE_BONES), 1, repaint);
        }

        EnableButton(
            GetDlgItem(owner_window, ID_TALK), 1, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_TRADE), 1, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_REST), 1, repaint);

        if (CUserGame::usergame->GetPace() == 0) {
            EnableButton(
                GetDlgItem(owner_window, ID_STEADY), 1, repaint);
        } else if (CUserGame::usergame->GetPace() == 1) {
            EnableButton(
                GetDlgItem(owner_window, ID_STRENUOUS), 1, repaint);
        } else {
            EnableButton(
                GetDlgItem(owner_window, ID_GRUELING), 1, repaint);
        }
    } else {
        EnableButton(
            GetDlgItem(owner_window, ID_DROP), 0, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_STATUS), 0, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_GUIDE), 0, repaint);

        if (CUserGame::usergame->GetRations() == 0) {
            EnableButton(
                GetDlgItem(owner_window, ID_FILLING), 0, repaint);
        } else if (CUserGame::usergame->GetRations() == 1) {
            EnableButton(
                GetDlgItem(owner_window, ID_MEAGER), 0, repaint);
        } else {
            EnableButton(
                GetDlgItem(owner_window, ID_BARE_BONES), 0, repaint);
        }

        EnableButton(
            GetDlgItem(owner_window, ID_TALK), 0, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_TRADE), 0, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_REST), 0, repaint);

        if (CUserGame::usergame->GetPace() == 0) {
            EnableButton(
                GetDlgItem(owner_window, ID_STEADY), 0, repaint);
        } else if (CUserGame::usergame->GetPace() == 1) {
            EnableButton(
                GetDlgItem(owner_window, ID_STRENUOUS), 0, repaint);
        } else {
            EnableButton(
                GetDlgItem(owner_window, ID_GRUELING), 0, repaint);
        }
    }

    if (wagonState != rivercrossing && wagonState != setuprivercrossing) {
        EnableButton(
            GetDlgItem(owner_window, ID_HUNT), 1, repaint);
    } else {
        EnableButton(
            GetDlgItem(owner_window, ID_HUNT), 0, repaint);
    }

    // Store has its own rule. The party must be stopped or suspended
    // at a fort (type 2) or at Independence (route index 0).
    if ((simState == simstopped || simState == simsuspended) &&
        atLandmark != 0 &&
        (CLandmark::landmark->GetLandmarkType() == 2 ||
         CUserGame::usergame->GetNextLandmark() == 0)) {
        EnableButton(
            GetDlgItem(owner_window, ID_STORE), 1, repaint);
    } else {
        EnableButton(
            GetDlgItem(owner_window, ID_STORE), 0, repaint);
    }

    // Outside a crossing, only an explicit stop enables Continue.
    // Suspended travel keeps Time Out enabled just as moving travel does.
    if (wagonState != setuprivercrossing && wagonState != rivercrossing) {
        if (simState == simstopped) {
            EnableButton(
                GetDlgItem(owner_window, ID_CONTINUE), 1, repaint);
            EnableButton(
                GetDlgItem(owner_window, ID_TIMEOUT), 0, repaint);
        } else {
            EnableButton(
                GetDlgItem(owner_window, ID_CONTINUE), 0, repaint);
            EnableButton(
                GetDlgItem(owner_window, ID_TIMEOUT), 1, repaint);
        }
    } else {
        EnableButton(
            GetDlgItem(owner_window, ID_CONTINUE), 0, repaint);
        EnableButton(
            GetDlgItem(owner_window, ID_TIMEOUT), 0, repaint);
    }
}

#pragma optimize("", on)

// 0042a3c0
//
// IsAtLandmark returns the flag set on reaching a landmark.
int IsAtLandmark()
{
    return TravelClass::atLandmark;
}

// 00405df0
//
// Hide the landmark title. The bitmap is drawn separately.
#pragma optimize("s", off)
#pragma optimize("t", on)
void LandmarkDisplay::Hide()
{
    ShowWindow(hLandmarkTitle, 0);
}
#pragma optimize("", on)

// 00405db0
//
// Draw the landmark bitmap before showing its title window.
#pragma optimize("s", off)
#pragma optimize("t", on)
void LandmarkDisplay::Display(void*, void* dc)
{
    landmarkDIB->Display(dc, 0, 0);

    if (IsWindowVisible(hLandmarkTitle) == 0) {
        ShowWindow(hLandmarkTitle, 5);
    }
}
#pragma optimize("", on)

// 00428e80
//
// Draws the remaining river-crossing sprite layers after the two primary
// overlay passes have already been rendered.
#pragma optimize("s", off)
#pragma optimize("t", on)
#include "../river/river.h"
// Refresh the crossing and sinking sprites, then the four debris slots.
// The two riverbanks occupy slots zero and one and stay in place here.
void RiverCrossClass::ShowWagon(void* dc, unsigned long)
{
    void* render_dc = dc;

    RefreshObject(render_dc, 2);
    RefreshObject(render_dc, 3);
    RefreshObject(render_dc, 4);
    RefreshObject(render_dc, 5);
    RefreshObject(render_dc, 6);
    RefreshObject(render_dc, 7);
}
#pragma optimize("", on)

// 00405f70
//
// Restores the trail-map base bitmap, resets the drawn progress segment, and
// advances the progress-meter line to the requested travel progress.
#pragma optimize("s", off)
#pragma optimize("t", on)
void MapClass::Display(void* window, void* dc, int mileMarker)
{
    if (mapDIB)
        mapDIB->Display(dc, 0, 0);
    curPoint = 0;
    Update(window, mileMarker);
}
#pragma optimize("", on)

// 00428ed0
//
// Stops active sndPlaySound playback and, when the wave-audio backend is
// enabled, stops the current MCI wave device without closing it.
#pragma optimize("s", off)
#pragma optimize("t", on)
void RiverCrossClass::Stop()
{
    if (Main::soundOn != 0) {
        sndPlaySoundA(0, 0);

        if (Main::cdROMversion != 0) {
            StopMCI();
        }
    }
}
#pragma optimize("", on)

// 00401ed0
//
// Resizes a child dialog control without moving it or changing z-order.
#pragma optimize("s", off)
#pragma optimize("t", on)
void ResizeControl(
    void* dialog,
    int control_id,
    int width,
    int height)
{
    void* control = GetDlgItem(dialog, control_id);
    if (control != 0) {
        SetWindowPos(control, 0, 0, 0, width, height, 6);
    }
}
#pragma optimize("", on)
