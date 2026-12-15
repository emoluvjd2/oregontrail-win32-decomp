#ifndef OTWIN16_TRAVEL_H
#define OTWIN16_TRAVEL_H

#include "otctrl.h"
#include "trvbox.h"
#include "river.h"

class LogClass;

// TRAVEL.H. The dialog requests a timer tick every 50 ms. WM_TIMER
// calls CycleColors even while stopped, but the CD routine returns
// immediately. Only simmoving calls Update and Animate.
//
// Stop resets the buttons. Suspend pauses a running trip for a dialog or
// event, preserving simstopped if the player has already stopped. The
// caller saves the previous state to decide whether to continue.
enum SimState {
    simmoving,
    simstopped,
    simsuspended
};

// The wagon can be on the trail while the simulation is stopped.
// At a river, choosing a crossing and watching it are separate states.
// Both disable the travel buttons. The animation runs with simmoving.
enum WagonState {
    wagonmoving,
    setuprivercrossing,
    rivercrossing
};

// TravelDlgProc owns one TravelClass for the life of the dialog.
// Init constructs the map, journal, landmark and ox displays. Cleanup
// releases these and the procedure instances before the dialog closes.
//
// The fields here describe the live screen. Saving a game persists the
// journey record and journal text separately in LOADSAVE.CPP.
class TravelClass {
    DLGPROC lpGBDlgProc, lpStatusDlgProc;

    // Resource IDs 4100 through 4147 form sixteen groups of three.
    // The pace buttons share one position, as do the ration buttons.
    DIBObj dropBtnUp, dropBtnDown, dropBtnDim;
    DIBObj guideBtnUp, guideBtnDown, guideBtnDim;
    DIBObj statusBtnUp, statusBtnDown, statusBtnDim;
    DIBObj fillingBtnUp, fillingBtnDown, fillingBtnDim;
    DIBObj meagerBtnUp, meagerBtnDown, meagerBtnDim;
    DIBObj bareBonesBtnUp, bareBonesBtnDown, bareBonesBtnDim;
    DIBObj storeBtnUp, storeBtnDown, storeBtnDim;
    DIBObj tradeBtnUp, tradeBtnDown, tradeBtnDim;
    DIBObj talkBtnUp, talkBtnDown, talkBtnDim;
    DIBObj restBtnUp, restBtnDown, restBtnDim;
    DIBObj steadyBtnUp, steadyBtnDown, steadyBtnDim;
    DIBObj strenuousBtnUp, strenuousBtnDown, strenuousBtnDim;
    DIBObj gruelingBtnUp, gruelingBtnDown, gruelingBtnDim;
    DIBObj huntBtnUp, huntBtnDown, huntBtnDim;
    DIBObj continueBtnUp, continueBtnDown, continueBtnDim;
    DIBObj timeoutBtnUp, timeoutBtnDown, timeoutBtnDim;

    LandmarkDisplay *landmarkDisplay;
    MapClass *map;
    RaisedPanel conditionsPanel;
    DIBObj weatherDIBs[12];
    DIBObj thermDIB;
    tagPALETTEENTRY waterCycle[num_water_colors];
    tagPALETTEENTRY fireCycle[num_fire_colors];

public:
    int ArrivedAtLandmark(HWND hDlg);
    int CheckContinue(HWND hDlg);
    int CheckLocation(HWND hDlg, int *estMilesToNextLandmark);
    int ContinueFromLandmark(HWND hDlg);
    int ContinueOnTrail(HWND hDlg, int canContinue, int estMileMark);
    void DisplayTherm(HDC hDC);
    void DisplayWeather(HDC hDC);
    void EnableButton(HWND hButton, int enable, int redraw);
    int GetRoute(HWND hDlg);
    void HandleRiverCrossingResults(HWND hDlg);
    int InitRiverCrossing(HWND hDlg);
    int OnTheTrail();
    int RestAtLandmark(HWND hDlg);

    // Rest and delays advance the calendar in whole days. Travel on
    // the trail divides both day and night into two timed phases.
    int UpdateHalfDay(HWND hDlg);
    int UpdateHalfNight(HWND hDlg);
    int UpdateRiverCrossing(HWND hDlg);
    void UpdateTicCounts();
    int UpdateWaitDay(HWND hDlg);
    int WaitAtRiver(HWND hDlg);

    // The dialog and command handlers share this state with the timer.
    DIBObj background;
    unsigned int hTimer;
    LogClass *trailLog;
    TrottyOxClass *trottyOx;
    RiverCrossClass *riverCrossing;

    int curTalker;
    SimState simState;
    WagonState wagonState;
    int eventInProgress, checkOutcome;

    // WM_TIMER and the river wait loop both increment tics. Update
    // advances trailTics and resets it at transitions such as nightfall.
    unsigned long tics, trailTics;
    unsigned long ticsPerHalfDay, ticsPerHalfNight;
    unsigned long ticsPerWaitDay, ticsPerRiverCrossing;

    // The two spellings of time of day occur in the CD record.
    // Update uses the final, word-sized field to select the next phase.
    unsigned long timeofDay;

    // Update increments travelTics only while OnTheTrail is true.
    // EstimateDistance converts that fraction of the day to miles.
    unsigned long travelTics, travelTicsPerDay, ticsPerMile;
    int timeOfDay;

    friend int far pascal TravelDlgProc(HWND, unsigned short, unsigned short, long);

    // The timer drives animation independently of the travel commands.
    // Commands can suspend the simulation while a dialog is open.
    void Animate(HWND hDlg);
    void Cleanup();
    void ChangePace(HWND hDlg, int oldPace, int newPace);
    void ChangeRations(HWND hDlg, int oldRations, int newRations);
    int Continue(HWND hDlg);
    void CycleColors();
    void Display(HWND hDlg, HDC hDC);
    void DisplayOxBoxCondition(HWND hDlg);

    void DoDrop(HWND hDlg);
    void DoGuideBook(HWND hDlg, int page);
    void DoPace(HWND hDlg);
    void DoRations(HWND hDlg);
    void DoRest(HWND hDlg);
    void DoStatus(HWND hDlg);
    void DoTalk(HWND hDlg);
    void DoTrade(HWND hDlg);

    void DrawBtnDim(HDC hDC, UINT id);
    void DrawBtnDown(HDC hDC, UINT id);
    void DrawBtnUp(HDC hDC, UINT id);

    // EstimateDistance includes today's partial mileage without changing
    // the saved total or distance to the next landmark.
    void EstimateDistance(int *estMilesToNextLandmark, int *estMileMark);
    void Init(HINSTANCE hInstance, HWND hDlg);
    void Resume(HWND hDlg);
    void SetTunes(HWND hDlg);
    void SetButtons(HWND hDlg, int redraw);
    void Stop(HWND hDlg);
    void Suspend(HWND hDlg);
    void Update(HWND hDlg);
    void UpdateConditions(HWND hDlg);
};
typedef char TravelSize[sizeof(TravelClass) == 1882 ? 1 : -1];

// DoDrop passes this record to dialog 240 by address. The dialog updates
// the supplies. DoDrop uses the result for the journal and display.
//
// item is the supply index, or -1 to skip the entry. qty counts boxes
// for ammunition. For food the dialog can subtract the perishable
// portion before returning the quantity to the caller.
struct DropInfo {
    short item;
    short qty;
};
typedef char DropInfoSizeCheck[sizeof(DropInfo) == 4 ? 1 : -1];

#endif
