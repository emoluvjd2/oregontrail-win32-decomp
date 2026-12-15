#ifndef OTWIN_TRAIL_TRAVEL_CLASS_H
#define OTWIN_TRAIL_TRAVEL_CLASS_H

#include <stddef.h>
#include <windows.h>
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/otctrl.h"

struct LandmarkDisplay;
struct LogClass;
struct MapClass;
struct RiverCrossClass;
struct TrottyOxClass;

enum SimState { simmoving, simstopped, simsuspended };
enum WagonState { wagonmoving, setuprivercrossing, rivercrossing };

#define ID_CONTINUE 4050
#define ID_TIMEOUT 4051
#define ID_DROP 4052
#define ID_GUIDE 4053
#define ID_STATUS 4054
#define ID_FILLING 4055
#define ID_MEAGER 4056
#define ID_BARE_BONES 4057
#define ID_STORE 4058
#define ID_TRADE 4059
#define ID_TALK 4060
#define ID_REST 4061
#define ID_STEADY 4062
#define ID_STRENUOUS 4063
#define ID_GRUELING 4064
#define ID_HUNT 4065

#define ID_FOOD 4209
#define ID_HEALTH 4211
#define ID_WEIGHT 4217
#define ID_WAGON_STATE 4219
#define ID_JOURNAL 4350

// TRAVEL.CPP. The two dialog procedures and button images precede the
// display objects. Continue and Timeout are last despite their lower IDs.
struct TravelClass {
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
    PALETTEENTRY waterCycle[8];
    PALETTEENTRY fireCycle[6];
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
    void ChangePace(HWND hDlg, int previous, int next);
    void ChangeRations(HWND hDlg, int previous, int next);
    int CheckContinue(HWND hDlg);
    int CheckLocation(HWND hDlg, int* stop);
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
    void EnableButton(HWND control, int enabled, int repaint);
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
    static TravelClass *traveling;
    static int atLandmark;
};

typedef char TravelClassSizeCheck[sizeof(TravelClass) == 0xa58 ? 1 : -1];
typedef char TravelDropCheck[offsetof(TravelClass, dropBtnUp) == 8 ? 1 : -1];
typedef char TravelTimeoutCheck[offsetof(TravelClass, timeoutBtnDim) == 0x760 ? 1 : -1];
typedef char TravelLandmarkCheck[offsetof(TravelClass, landmarkDisplay) == 0x788 ? 1 : -1];
typedef char TravelWeatherCheck[offsetof(TravelClass, weatherDIBs) == 0x7a0 ? 1 : -1];
typedef char TravelThermCheck[offsetof(TravelClass, thermDIB) == 0x980 ? 1 : -1];
typedef char TravelBackgroundCheck[offsetof(TravelClass, background) == 0x9e0 ? 1 : -1];
typedef char TravelStateCheck[offsetof(TravelClass, simState) == 0xa1c ? 1 : -1];
typedef char TravelTimeCheck[offsetof(TravelClass, timeOfDay) == 0xa54 ? 1 : -1];

#endif
