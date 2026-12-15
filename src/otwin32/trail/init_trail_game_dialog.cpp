#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "../audio/playback_state.h"
#include "../river/river.h"
#include "usergame.h"
#include "../app/gendlg.h"
#include "landmark.h"
#include "../app/main.h"
#include "trvbox.h"
#include "trail_display_windows.h"
#include "trail_journal_state.h"
#include "trail_map_composite.h"
#include "usermsg.h"

// TRAVEL.CPP. Restore the trail display from the current game at 0x0042c2e0.
// The timer drives the dialog even while the wagon is stopped.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This recovery source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "user32.lib")

int TravelClass::atLandmark;

// TRAVEL.CPP clears shutDown on entry to TravelClass::Init (Win16 26:1f26).
static int shutDown;

#pragma optimize("s", off)
#pragma optimize("t", on)

void TravelClass::Init(
        HMODULE module,
        HWND dialog)
{
    HMODULE resource_module = module;
    HWND owner_dialog = dialog;

    shutDown = 0;
    travelTics = 1;
    trailTics = 1;
    tics = 1;
    SoundState::midi_playing = 0;

    trailLog =
        new LogClass(
            resource_module,
            owner_dialog,
            (const char*)0x0fa1);
    landmarkDisplay =
        new LandmarkDisplay(
            resource_module,
            owner_dialog,
            (const char*)0x0fa0);
    map =
        new MapClass(
            resource_module,
            (const char*)0x0fa2);
    trottyOx =
        new TrottyOxClass(
            resource_module,
            owner_dialog,
            (const char*)0x0fa7);
    riverCrossing = 0;

    background.LoadRes(Main::hInstance, 0x2714);

    dropBtnUp.LoadRes(resource_module, 0x1004);
    dropBtnDown.LoadRes(resource_module, 0x1005);
    dropBtnDim.LoadRes(resource_module, 0x1006);
    guideBtnUp.LoadRes(resource_module, 0x1007);
    guideBtnDown.LoadRes(resource_module, 0x1008);
    guideBtnDim.LoadRes(resource_module, 0x1009);
    statusBtnUp.LoadRes(resource_module, 0x100a);
    statusBtnDown.LoadRes(resource_module, 0x100b);
    statusBtnDim.LoadRes(resource_module, 0x100c);
    fillingBtnUp.LoadRes(resource_module, 0x100d);
    fillingBtnDown.LoadRes(resource_module, 0x100e);
    fillingBtnDim.LoadRes(resource_module, 0x100f);
    meagerBtnUp.LoadRes(resource_module, 0x1010);
    meagerBtnDown.LoadRes(resource_module, 0x1011);
    meagerBtnDim.LoadRes(resource_module, 0x1012);
    bareBonesBtnUp.LoadRes(resource_module, 0x1013);
    bareBonesBtnDown.LoadRes(resource_module, 0x1014);
    bareBonesBtnDim.LoadRes(resource_module, 0x1015);
    storeBtnUp.LoadRes(resource_module, 0x1016);
    storeBtnDown.LoadRes(resource_module, 0x1017);
    storeBtnDim.LoadRes(resource_module, 0x1018);

    // Each side of the dialog has one slot for three alternative buttons.
    // Show the current ration on the left and the current pace on the right.
    if (CUserGame::usergame->Rations != 0) {
        ShowWindow(GetDlgItem(owner_dialog, ID_FILLING), 0);
    }
    if (CUserGame::usergame->Rations != 1) {
        ShowWindow(GetDlgItem(owner_dialog, ID_MEAGER), 0);
    }
    if (CUserGame::usergame->Rations != 2) {
        ShowWindow(GetDlgItem(owner_dialog, ID_BARE_BONES), 0);
    }

    tradeBtnUp.LoadRes(resource_module, 0x1019);
    tradeBtnDown.LoadRes(resource_module, 0x101a);
    tradeBtnDim.LoadRes(resource_module, 0x101b);
    talkBtnUp.LoadRes(resource_module, 0x101c);
    talkBtnDown.LoadRes(resource_module, 0x101d);
    talkBtnDim.LoadRes(resource_module, 0x101e);
    restBtnUp.LoadRes(resource_module, 0x101f);
    restBtnDown.LoadRes(resource_module, 0x1020);
    restBtnDim.LoadRes(resource_module, 0x1021);
    steadyBtnUp.LoadRes(resource_module, 0x1022);
    steadyBtnDown.LoadRes(resource_module, 0x1023);
    steadyBtnDim.LoadRes(resource_module, 0x1024);
    strenuousBtnUp.LoadRes(resource_module, 0x1025);
    strenuousBtnDown.LoadRes(resource_module, 0x1026);
    strenuousBtnDim.LoadRes(resource_module, 0x1027);
    gruelingBtnUp.LoadRes(resource_module, 0x1028);
    gruelingBtnDown.LoadRes(resource_module, 0x1029);
    gruelingBtnDim.LoadRes(resource_module, 0x102a);
    huntBtnUp.LoadRes(resource_module, 0x102b);
    huntBtnDown.LoadRes(resource_module, 0x102c);
    huntBtnDim.LoadRes(resource_module, 0x102d);

    if (CUserGame::usergame->Pace != 0) {
        ShowWindow(GetDlgItem(owner_dialog, ID_STEADY), 0);
    }
    if (CUserGame::usergame->Pace != 1) {
        ShowWindow(GetDlgItem(owner_dialog, ID_STRENUOUS), 0);
    }
    if (CUserGame::usergame->Pace != 2) {
        ShowWindow(GetDlgItem(owner_dialog, ID_GRUELING), 0);
    }

    continueBtnUp.LoadRes(resource_module, 0x102e);
    continueBtnDown.LoadRes(resource_module, 0x102f);
    continueBtnDim.LoadRes(resource_module, 0x1030);
    timeoutBtnUp.LoadRes(resource_module, 0x1031);
    timeoutBtnDown.LoadRes(resource_module, 0x1032);
    timeoutBtnDim.LoadRes(resource_module, 0x1033);

    SetDlgControl(owner_dialog, ID_DROP, 5, 0x00c);
    SetDlgControl(owner_dialog, ID_GUIDE, 5, 0x060);
    SetDlgControl(owner_dialog, ID_STATUS, 5, 0x0b4);
    if (CUserGame::usergame->Rations == 0) {
        SetDlgControl(
            owner_dialog, ID_FILLING, 5, 0x108);
    } else if (CUserGame::usergame->Rations == 1) {
        SetDlgControl(
            owner_dialog, ID_MEAGER, 5, 0x108);
    } else {
        SetDlgControl(
            owner_dialog, ID_BARE_BONES, 5, 0x108);
    }
    SetDlgControl(owner_dialog, ID_STORE, 5, 0x15c);
    SetDlgControl(owner_dialog, ID_TRADE, 0x23e, 0x00c);
    SetDlgControl(owner_dialog, ID_TALK, 0x23e, 0x060);
    SetDlgControl(owner_dialog, ID_REST, 0x23e, 0x0b4);
    if (CUserGame::usergame->Pace == 0) {
        SetDlgControl(
            owner_dialog, ID_STEADY, 0x23e, 0x108);
    } else if (CUserGame::usergame->Pace == 1) {
        SetDlgControl(
            owner_dialog, ID_STRENUOUS, 0x23e, 0x108);
    } else {
        SetDlgControl(
            owner_dialog, ID_GRUELING, 0x23e, 0x108);
    }
    SetDlgControl(owner_dialog, ID_HUNT, 0x23e, 0x15c);
    SetDlgControl(owner_dialog, ID_CONTINUE, 0x043, 0x0d2);
    SetDlgControl(owner_dialog, ID_TIMEOUT, 0x0d8, 0x0d2);

    conditionsPanel.LoadRes(
        resource_module,
        MAKEINTRESOURCE(0x0faa));

    // The twelve weather pictures use the same panel coordinates.
    int frame_index = 0;
    DIBObj* frame =
        &weatherDIBs[0];
    do {
        frame->LoadRes(resource_module, 0x109a);
        frame->LoadDIB(
            resource_module,
            static_cast<unsigned short>(frame_index + 0x3cf1),
            0,
            0,
            0,
            0);
        ++frame;
        ++frame_index;
    } while (frame_index < 12);

    thermDIB.LoadRes(resource_module, 0x109b);

    // Refresh distances without advancing the wagon. Being exactly at
    // a landmark also determines whether to play its tune on entry.
    CUserGame::usergame->UpdateMiles(0);
    wagonState = wagonmoving;
    simState = simstopped;
    SetButtons(owner_dialog, 1);
    eventInProgress = 0;
    checkOutcome = 0;
    curTalker = 0;

    if (CUserGame::usergame->MilesToNext == 0) {
        atLandmark = 1;
        if (Main::musicOn != 0 && simState != simmoving) {
            landmarkDisplay->
                PlayTune(owner_dialog);
        }
    } else {
        atLandmark = 0;
    }

    timeOfDay = 0;
    UpdateTicCounts();

    landmarkDisplay->
        Set(
            CLandmark::landmark->GetSceneID(),
            (CLandmark::landmark->landmarkID + 0x0d) * 0x10,
            0);

    trottyOx->SetLandmark(Main::hSuppInst, CLandmark::landmark->littlebmp);

    UpdateConditions(owner_dialog);

    trailLog->AddEntry(
            CUserMessage::usermessage.message1stPerson);

    // The guide book and status dialogs have no callbacks yet.
    // Start the 50 ms timer with no callback so Windows posts WM_TIMER.
    lpGBDlgProc = 0;
    lpStatusDlgProc = 0;
    hTimer = SetTimer(owner_dialog, 0x1324, 0x32, 0);

    SetButtons(owner_dialog, 0);

    // First give every button the standard size. Continue and Timeout
    // have their own dimensions and are resized again below.
    int control_id = ID_CONTINUE;
    do {
        ResizeControl(
            owner_dialog,
            control_id,
            traveling->dropBtnUp.width,
            traveling->dropBtnUp.height);
        ++control_id;
    } while (control_id <= ID_HUNT);

    ResizeControl(
        owner_dialog,
        ID_CONTINUE,
        traveling->continueBtnUp.width,
        traveling->continueBtnUp.height);
    ResizeControl(
        owner_dialog,
        ID_TIMEOUT,
        traveling->timeoutBtnUp.width,
        traveling->timeoutBtnUp.height);
}

#pragma optimize("", on)
