#ifndef OTWIN_TRAIL_TRAVEL_CLASS_H
#define OTWIN_TRAIL_TRAVEL_CLASS_H

#include "../graphics/otctrl.h"
#include "../app/video_mode.h"

#include "trvbox.h"

struct LandmarkDisplay;
struct LogClass;
struct MapClass;
struct RiverCrossClass;

enum SimState { simmoving, simstopped, simsuspended };
enum WagonState { wagonmoving, setuprivercrossing, rivercrossing };

// TRAVEL.CPP. The two dialog procedures and button images precede the
// display objects. Continue and Timeout are last despite their lower IDs.
struct TravelClass {
private:
    DLGPROC lpGBDlgProc, lpStatusDlgProc;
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

    LandmarkDisplay* landmarkDisplay;
    MapClass* map;
    RaisedPanel conditionsPanel;
    DIBObj weatherDIBs[12];
    DIBObj thermDIB;
    tagPALETTEENTRY waterCycle[ScreenMode::kWaterColorCount];
    tagPALETTEENTRY fireCycle[ScreenMode::kSecondColorCount];

public:
    DIBObj background;
    UINT hTimer;
    LogClass* trailLog;
    TrottyOxClass* trottyOx;
    RiverCrossClass* riverCrossing;
    int curTalker;
    SimState simState;
    WagonState wagonState;
    int eventInProgress, checkOutcome;
    unsigned long tics, trailTics;
    unsigned long ticsPerHalfDay, ticsPerHalfNight, ticsPerWaitDay, ticsPerRiverCrossing;
    unsigned long timeofDay;
    unsigned long travelTics, travelTicsPerDay, ticsPerMile;
    int timeOfDay;

    TravelClass();
    void Animate(HWND hDlg);
    int ArrivedAtLandmark(HWND hDlg);
    void ChangePace(HWND hDlg, int oldPace, int newPace);
    void ChangeRations(HWND hDlg, int oldRations, int newRations);
    int CheckContinue(HWND hDlg);
    int CheckLocation(HWND hDlg, int* estMilesToNextLandmark);
    void Cleanup();
    int Continue(HWND hDlg);
    int ContinueFromLandmark(HWND hDlg);
    int ContinueOnTrail(HWND hDlg, int canContinue, int estMileMark);
    void CycleColors();
    void Display(HWND hDlg, HDC hDC);
    void DisplayOxBoxCondition(HWND hDlg);
    void DisplayTherm(HDC hDC);
    void DisplayWeather(HDC hDC);
    void DoDrop(HWND hDlg);
    void DoGuideBook(HWND hDlg, long guidePage);
    void DoPace(HWND hDlg);
    void DoRations(HWND hDlg);
    void DoRest(HWND hDlg);
    void DoStatus(HWND hDlg);
    void DoTalk(HWND hDlg);
    void DoTrade(HWND hDlg);
    void DrawBtnDim(HDC hDC, UINT id);
    void DrawBtnDown(HDC hDC, UINT id);
    void DrawBtnUp(HDC hDC, UINT id);
    void EnableButton(HWND hButton, int enable, int redraw);
    void EstimateDistance(int* estMilesToNextLandmark, int* estMileMark);
    int GetRoute(HWND hDlg);
    void HandleRiverCrossingResults(HWND hDlg);
    void Init(HINSTANCE hInstance, HWND hDlg);
    int InitRiverCrossing(HWND hDlg);
    int OnTheTrail();
    int RestAtLandmark(HWND hDlg);
    void Resume(HWND hDlg);
    void SetButtons(HWND hDlg, int repaint);
    void SetTunes(HWND hDlg);
    void Stop(HWND hDlg);
    void Suspend(HWND hDlg);
    void Update(HWND hDlg);
    void UpdateConditions(HWND hDlg);
    int UpdateHalfDay(HWND hDlg);
    int UpdateHalfNight(HWND hDlg);
    int UpdateRiverCrossing(HWND hDlg);
    void UpdateTicCounts();
    int UpdateWaitDay(HWND hDlg);
    int WaitAtRiver(HWND hDlg);

    void UpdateStopDisplay(int keepLabel);

    // Shared by the travel dialog and its owner-drawn controls.
    static TravelClass* traveling;
    static int atLandmark;
};

enum TravelField {
    ID_DATE = 4201,
    ID_DESTINATION = 4204,
    ID_MILES_TO_GO = 4205,
    ID_MILES_TRAVELED = 4207,
    ID_FOOD = 4209,
    ID_HEALTH = 4211,
    ID_RATIONS = 4213,
    ID_PACE = 4215,
    ID_WEIGHT = 4217,
    ID_WAGON_STATE = 4219,
    ID_JOURNAL = 4350
};

// The pace and ration choices occupy consecutive runs of control IDs.
enum TravelButton {
    ID_CONTINUE = 4050,
    ID_TIMEOUT,
    ID_DROP,
    ID_GUIDE,
    ID_STATUS,
    ID_FILLING,
    ID_MEAGER,
    ID_BARE_BONES,
    ID_STORE,
    ID_TRADE,
    ID_TALK,
    ID_REST,
    ID_STEADY,
    ID_STRENUOUS,
    ID_GRUELING,
    ID_HUNT
};

#endif
