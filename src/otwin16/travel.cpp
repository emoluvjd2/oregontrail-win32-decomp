// Advance the journey between landmarks.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "constant.h"

// Travel connects the clock, the party and the current route.
// A stop or a pending event can interrupt the wagon before it
// reaches the next landmark.

#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "oregon.h"
#include "otctrl.h"
#include "log.h"
#include "trvbox.h"
#include "animate.h"
#include "hunting.h"
#include "rivmodel.h"
#include "river.h"
#include "travel.h"

#include "midi.h"

// The travel window receives completion notices for the sequencer.
// Check the device ID before resuming the journey.

// The travel dialog owns the clock, but event handlers also need
// to know whether the wagon is stopped at a landmark. The flag
// stays set until the party leaves the stop.
//
// GenerateRandomEvents consults IsAtLandmark before dispatching
// a travel event. If the wagon cannot move, that event loses its
// turn. A handler scheduled for a later time keeps its turn.
//
// A pause between landmarks still leaves atLandmark clear.
static int shutDown;
static int atLandmark;

int IsAtLandmark()
{
    return atLandmark;
}

// TravelDlgProc creates and deletes the dialog object. The landmark
// flag remains accessible even when the dialog is closed.
static TravelClass *traveling;

enum { OTM_REFRESH_STATUS = WM_USER + 126 };

enum RiverMethodDialog { kFerryOrGuide = 234, kFerryOnly, kGuideOnly, kNoAssistance };

// Descriptive names for the value fields in travel dialog 216.
enum TravelField {
    ID_DATE = 4201, ID_DESTINATION = 4204, ID_MILES_TO_GO = 4205,
    ID_MILES_TRAVELED = 4207, ID_FOOD = 4209, ID_HEALTH = 4211,
    ID_RATIONS = 4213, ID_PACE = 4215, ID_WEIGHT = 4217, ID_WAGON_STATE = 4219,
    ID_JOURNAL = 4350
};

// The pace and ration choices occupy consecutive runs of control IDs.
enum TravelButton {
    ID_CONTINUE = 4050, ID_TIMEOUT, ID_DROP, ID_GUIDE, ID_STATUS,
    ID_FILLING, ID_MEAGER, ID_BARE_BONES, ID_STORE, ID_TRADE, ID_TALK, ID_REST,
    ID_STEADY, ID_STRENUOUS, ID_GRUELING, ID_HUNT
};

// Draw the moving portion of the scene between full repaints.
void TravelClass::Animate(HWND hDlg)
{
    HDC hDC;

    // A river crossing takes priority over both the stationary landmark
    // and the walking wagon. A damaged wagon keeps its existing picture.
    hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);

    if (wagonState == rivercrossing) {

        riverCrossing->Animate(hDC, trailTics);

    } else if (atLandmark) {

        if (!usergame->GetWagonCondition())
            landmarkDisplay->Display(hDlg, hDC);

    } else if (!usergame->GetWagonCondition()) {

        trottyOx->DisplayOx(hDC, trailTics, travelTics, travelTicsPerDay,
                            timeOfDay, 0);
    }

    ReleaseDC(hDlg, hDC);
}

// Commit the final miles and log the arrival. Replace the approaching
// landmark with the full scene and its caption. The party stays stopped
// until the player continues.
int TravelClass::ArrivedAtLandmark(HWND hDlg)
{
    usergame->Arrived();
    trailLog->AddEntry(landmark->JounalEntry());
    landmarkDisplay->Set(landmark->GetSceneID(), landmark->GetName(), 0);
    Stop(hDlg);
    UpdateConditions(hDlg);
    if (Main::musicOn && simState != simmoving)
        landmarkDisplay->PlayTune(hDlg);

    return 0;
}

// Pace and rations each use three buttons at one screen position.
// The choice is a zero-based offset into the corresponding group.
// Leave the hidden buttons in place for later changes.
void TravelClass::ChangePace(HWND hDlg, int oldPace, int newPace)
{
    ShowWindow(GetDlgItem(hDlg, ID_STEADY + oldPace), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, ID_STEADY + newPace), SW_SHOW);
}

// Switch the visible ration button. DoRations records the new
// setting separately so it can compare the two values before
// adding a journal entry.
void TravelClass::ChangeRations(HWND hDlg, int oldRations, int newRations)
{
    ShowWindow(GetDlgItem(hDlg, ID_FILLING + oldRations), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, ID_FILLING + newRations), SW_SHOW);
}

// Check the team first, then the wagon parts in repair order.
//
// Report at most one problem per attempt. A party without survivors
// also cannot move, but has no separate message here.
// The caller can still let a resting day pass while travel is blocked.

int TravelClass::CheckContinue(HWND hDlg)
{
    int canContinue = 0;
    signed char *Title = "Can't Continue";
    // Check the oxen first, then the wheel, axle and tongue.
    if ((usergame->GetWagonCondition() & needox) || usergame->GetOxen() <= 0) {
        if (usergame->GetOxen() <= 0)
            OTMessageBox(hDlg, OT_TEXT_NO_OXEN, Title, 0);
        else
            OTMessageBox(hDlg, OT_TEXT_SICK_OX, Title, 0);
    } else {
        if (usergame->GetWagonCondition() & needwheel)
            OTMessageBox(hDlg, OT_TEXT_NEED_WHEEL, Title, 0);
        else if (usergame->GetWagonCondition() & needaxle)
            OTMessageBox(hDlg, OT_TEXT_NEED_AXLE, Title, 0);
        else if (usergame->GetWagonCondition() & needtongue)
            OTMessageBox(hDlg, OT_TEXT_NEED_TONGUE, Title, 0);
        else if (usergame->PeopleCount() > 0)
            canContinue = 1;
    }
    return canContinue;
}

// Treat an estimate of zero as arrival only while the wagon can
// still travel. At the end of a day keep one mile on the display
// until the remaining trip can be completed.
int TravelClass::CheckLocation(HWND hDlg, int *estMilesToNextLandmark)
{
    if (*estMilesToNextLandmark <= 0)
    {
        if (!usergame->GetWagonCondition() &&
            travelTics < travelTicsPerDay) {
            *estMilesToNextLandmark = 0;
            atLandmark = 1;
        } else
            *estMilesToNextLandmark = 1;

        // The last two routes into the valley end the journey even
        // if the estimate was just adjusted for a stopped wagon.
        if (landmark->GetLandmarkID() == columbia_river ||
            landmark->GetLandmarkID() == barlow_toll_road)
            PostMessage(GetParent(hDlg), OTM_ARRIVE_IN_VALLEY, 0, 0L);
    }

    return 0;
}

// The procedure instances belong to this dialog. Free them before
// deleting its displays. Destroying the journal copies its text
// back to the global buffer for later use.
void TravelClass::Cleanup()
{
    if (!IsBadCodePtr(lpGBDlgProc))
        FreeProcInstance(lpGBDlgProc);
    if (!IsBadCodePtr(lpStatusDlgProc))
        FreeProcInstance(lpStatusDlgProc);

    // There is a crossing object only while the river scene is active.
    if (riverCrossing)
        delete riverCrossing;

    delete trailLog;
    delete landmarkDisplay;
    delete trottyOx;
    delete map;
}

// Start or resume the trip from the current view.
//
// A return of 100 tells the caller that the rafting window is
// taking over. Other paths return zero, including a failed attempt
// to continue. The simulation state records whether time advances.

int TravelClass::Continue(HWND hDlg)
{

    // Two distances serve different views. The remaining miles
    // position the next stop in the wagon view. The mile marker
    // is the total distance along the route, including the part
    // of the current day already traveled.

    int canContinue;

    int estMilesToNextLandmark;
    int estMileMark;

    // The non-CD path can reach CloseMidi twice when a wave
    // device was still active at the landmark.
    if (atLandmark && mci_playing) {
        CloseMCI();
        if (!Main::cdROMversion)
            CloseMidi();
    }
    if (!Main::cdROMversion)
        CloseMidi();

    // Changes to pace or simulation speed take effect here.
    UpdateTicCounts();

    // Read both distances before a route choice changes the destination.
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    // Check the party and wagon even if the next action is a rest.
    canContinue = CheckContinue(hDlg);

    if (atLandmark && (usergame->GetWagonCondition() & resting)) {
        RestAtLandmark(hDlg);

    } else {

        if (atLandmark && landmark->GetLandmarkType() == river && !usergame->GetWagonCondition()) {
            InitRiverCrossing(hDlg);

        } else if (atLandmark) {
            if (ContinueFromLandmark(hDlg) == 100)
                return 100;
        }
    }

    // The calls above can change both atLandmark and wagonState.
    //
    //     Current action        What happens to the travel view
    //     Rest at a stop        The landmark remains visible.
    //     Take the raft         Control has already returned above.
    //     Cancel a crossing     The party remains at the river.
    //     Begin a crossing      The crossing animation owns the view.
    //     Choose a route       The new landmark approaches as the
    //                          wagon travels toward it.
    //
    // During setup a crossing dialog can dispatch messages of its
    // own. Check both crossing states here before redrawing the
    // ordinary map and wagon.
    //
    // ContinueOnTrail also handles a party that cannot move. It
    // draws the trail first, then calls Stop to reset the controls.
    if (!atLandmark &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing)
        ContinueOnTrail(hDlg, canContinue, estMileMark);

    // Refresh the status fields even when the party stayed put.
    UpdateConditions(hDlg);

    return 0;
}

// Choose a route before advancing the next landmark. The Columbia
// River uses a separate rafting window. It leaves the travel dialog
// through a posted message and the special return value 100.

int TravelClass::ContinueFromLandmark(HWND hDlg)
{
    int which;

    // A second destination marks a fork. At other stops the
    // only valid choice is route zero.
    if (landmark->GetNextLandmark(1) > 0) {
        which = GetRoute(hDlg);
    } else {
        which = 0;
    }

    // The parent opens the rafting window on the next message.
    if (landmark->GetNextLandmark(which) == columbia_river) {

        PostMessage(GetParent(hDlg), OTM_START_RAFTING, 0, 0L);
        return 100;
    }

    // Resting keeps the current stop. On departure the visited
    // landmarks determine which path the map will draw.
    if (!(usergame->GetWagonCondition() & resting)) {
        usergame->UpdateLandmark(which);
        atLandmark = 0;
        map->SetPath();
        trottyOx->SetLandmark(Main::hSuppInst, landmark->GetLittleBmpID());
    }

    return 0;
}

// Redraw the wagon and map before deciding whether to run the clock.
// The active random event can supply its own wagon picture.
//
// The map uses the mileage estimate made before the player continued.
int TravelClass::ContinueOnTrail(HWND hDlg, int canContinue, int estMileMark)
{
    HDC hDC;

    // Select the game palette for the full repaint.
    hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    if (eventInProgress)
        trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                          timeOfDay, currentevent.eventID);
    else
        trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                          timeOfDay, 0);

    map->Display(hDlg, hDC, estMileMark);
    map->Update(hDlg, estMileMark);

    ReleaseDC(hDlg, hDC);

    if (canContinue)
    {

        simState = simmoving;
        wagonState = wagonmoving;
        SetButtons(hDlg, 1);
        if (Main::cdROMversion && Main::musicOn) {
            if (!midi_playing) {
                CloseMidi();
                SetTunes(hDlg);
                if (!usergame->GetWagonCondition()) {
                    CloseMCI();
                    PlayMidi(0);
                }
            } else {
                if (!usergame->GetWagonCondition()) {
                    CloseMCI();
                    PlayMidi(-1L);
                }
            }
        } else if (!Main::cdROMversion && Main::musicOn)
            CloseMidi();

    } else
        Stop(hDlg);

    // Either branch has now set the simulation state.
    return 0;
}

// The timer and the river wait loop both call this hook. The CD
// returns immediately, leaving the reserved palette ranges untouched.

void TravelClass::CycleColors()
{
    // Leave the palette in its current state.
    return;

    // The CD records a return on line 381 and the end of this
    // method on line 408. The compiler generated no drawing code
    // between those points. The remaining class fields still
    // show which colors the travel view could have cycled.
    //
    // TravelClass reserves two arrays of palette entries. Their
    // sizes correspond to these ranges in MainWindow::InitPalette.
    //
    //     Member        First entry     Last entry     Count
    //     waterCycle        113             120          8
    //     fireCycle         186             191          6
    //
    // Neither array is read by the travel timer. In particular,
    // WaitAtRiver can revisit the same tick many times without
    // changing the colors of the river.
    //
    // Other views do change palette entries. The rafting loop
    // moves the first of eight water colors to the end, then
    // passes all eight entries to AnimatePalette. It uses its
    // own copy and its own clock.
    //
    // The wagon view also updates its sky and ground colors in
    // TrottyOxClass::UpdateColors. Those updates use entries
    // 226 and 227 and do not depend on this hook.

}

// Repaint the full travel dialog. Draw the background around the
// journal, map and wagon view, then restore the original clip region.
// Each of the three views paints its own contents.
//
// The current route and time of day determine the foreground.
void TravelClass::Display(HWND hDlg, HDC hDC)
{
    int estMilesToNextLandmark;
    int estMileMark;

    // Save the incoming clip box before excluding the three
    // rectangles that have separate drawing code.
    tagRECT clipRect;
    unsigned int wholeRgn;
    GetClientRect(hDlg, &clipRect);
    wholeRgn = CreateRectRgn(clipRect.left, clipRect.top, clipRect.right, clipRect.bottom);
    SelectClipRgn(hDC, wholeRgn);
    ExcludeClipRect(hDC, trailLog->rect.left + 3, trailLog->rect.top + 3, trailLog->rect.right - 3, trailLog->rect.bottom - 3);
    ExcludeClipRect(hDC, trottyOx->rect.left, trottyOx->rect.top, trottyOx->rect.right, trottyOx->rect.bottom);
    ExcludeClipRect(hDC, map->rect.left, map->rect.top, map->rect.right, map->rect.bottom);
    background.Display(hDC, 0, 0);
    SelectClipRgn(hDC, wholeRgn);
    DeleteObject(wholeRgn);

    UpdateTicCounts();

    // A repaint uses the current pace and simulation speed.
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    // Keep the map and the wagon on the same travel estimate.
    DisplayWeather(hDC);
    DisplayTherm(hDC);

    trailLog->Display(hDC);

    // A crossing temporarily replaces the landmark and wagon.
    if (wagonState == rivercrossing) {
        landmarkDisplay->Hide();
        riverCrossing->Display(hDC, trailTics);
    } else if (atLandmark) {
        landmarkDisplay->Display(hDlg, hDC);
    } else {
        landmarkDisplay->Hide();
        map->Display(hDlg, hDC, estMileMark);
        map->Update(hDlg, estMileMark);
        if (eventInProgress)
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, currentevent.eventID);
        else
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, 0);
    }
    trailLog->ResetCaret();
}

// Repaint the foreground after a change in wagon condition.
// At a stop the large landmark picture covers the wagon.
// On the trail an event can replace the normal wagon image.
// Between events, pass zero so the wagon condition selects the picture.
void TravelClass::DisplayOxBoxCondition(HWND hDlg)
{
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    if (atLandmark) {
        landmarkDisplay->Display(hDlg, hDC);
    } else {
        landmarkDisplay->Hide();
        if (eventInProgress)
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, currentevent.eventID);
        else
            trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                              timeOfDay, 0);
    }
    ReleaseDC(hDlg, hDC);
}

// The caption strings occupy contiguous groups in the application.

enum TravelString {
    IDS_RATIONS = 80, IDS_PACE = 96, IDS_WEATHER = 112,
    IDS_TEMPERATURE = 128, IDS_GROUP_HEALTH = 176
};

// Display the thermometer and its caption.
//
// The bottom of the tube is 45 pixels below the bitmap origin.
// Each temperature step adds five pixels of mercury. The caption
// uses its own color scale, from blue for the coldest reading to
// red for the hottest.
void TravelClass::DisplayTherm(HDC hDC)
{
    int retval;
    int mercuryHeight;
    signed char text[40];
    short temperature;
    COLORREF oldTextColor;
    RECT clearRect;
    HFONT hOldFont;
    HPEN hOldPen, hPen;

    // Paint the empty tube first.
    thermDIB.Display(hDC, 0, 0);

    // The two-pixel pen straddles the center of the thermometer.
    hPen = CreatePen(PS_SOLID, 2, PALETTEINDEX(clr_redline));
    hOldPen = SelectObject(hDC, hPen);
    MoveTo(hDC, CenterX(thermDIB.rect) - 1, thermDIB.rect.top + 45);
    mercuryHeight = 45 - usergame->GetTemperature() * 5;
    LineTo(hDC, CenterX(thermDIB.rect) - 1, thermDIB.rect.top + mercuryHeight);
    SelectObject(hDC, hOldPen);
    retval = DeleteObject(hPen);

    // Restore the original pen before drawing the caption.
    hOldFont = SelectObject(hDC, Main::hSmallFont);
    SetBkMode(hDC, TRANSPARENT);
    SetTextAlign(hDC, TA_CENTER);
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_TEMPERATURE + usergame->GetTemperature(),
               text, sizeof text - 1);
    clearRect.left = thermDIB.rect.left - 15;
    clearRect.top = thermDIB.rect.bottom + 5;
    clearRect.right = thermDIB.rect.right + 15;
    clearRect.bottom = thermDIB.rect.bottom + 22;
    FillRect(hDC, &clearRect, Main::hBackBrush);
    temperature = usergame->GetTemperature();
    oldTextColor = GetTextColor(hDC);
    if (temperature == veryhot)
        SetTextColor(hDC, RGB(255, 0, 0));
    else if (temperature == hot)
        SetTextColor(hDC, RGB(127, 0, 0));
    else if (temperature == warm)
        SetTextColor(hDC, RGB(255, 0, 127));
    else if (temperature == cool)
        SetTextColor(hDC, RGB(127, 0, 127));
    else if (temperature == cold)
        SetTextColor(hDC, RGB(0, 0, 127));
    else
        SetTextColor(hDC, RGB(0, 0, 255));
    TextOut(hDC, CenterX(clearRect), clearRect.top, text, strlen(text));
    SetTextColor(hDC, oldTextColor);

    SelectObject(hDC, hOldFont);
}

// All twelve weather images share a rectangle. Use the first
// image to position the caption even when another image is visible.

void TravelClass::DisplayWeather(HDC hDC)
{
    signed char text[40];
    int oldAlign;
    RECT rect;
    HFONT hOldFont;

    // The weather value is both a bitmap index and a string offset.
    weatherDIBs[usergame->GetWeather()].Display(hDC, 0, 0);

    // Stop the caption background short of the thermometer.
    rect.left = conditionsPanel.rect.left + 3;
    rect.right = thermDIB.rect.left - 15;
    rect.top = weatherDIBs[0].rect.bottom + 5;
    rect.bottom = rect.top + 22;
    FillRect(hDC, &rect, Main::hBackBrush);

    // Center the caption beneath the icon.
    SetBkMode(hDC, TRANSPARENT);
    SetTextColor(hDC, 0);
    hOldFont = SelectObject(hDC, Main::hSmallFont);
    oldAlign = SetTextAlign(hDC, TA_CENTER);
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_WEATHER + usergame->GetWeather(),
               text, sizeof text - 1);
    TextOut(hDC, CenterX(weatherDIBs[0].rect), weatherDIBs[0].rect.bottom + 5,
            text, strlen(text));

    SetTextAlign(hDC, oldAlign);
    SelectObject(hDC, hOldFont);
}

// ShowModalDialog supplies the last argument to WM_INITDIALOG unless it is -1.
// Pointers refer to the caller's stack until the modal dialog closes.
//
//    Template   Module    Dialog            Argument
//    231-233    EXE       Choose route      &which
//    234-237    EXE       River crossing    &method
//    240        EXE       Drop supplies     &di
//    242        EXE       Rest              &daysToRest
//    243        EXE       Rations           &which
//    244        EXE       Pace              &which
//    245        DLL       Talk              curTalker
//    246-249    EXE       Event             -1
//    250        DLL       Guide book        page
//    252        EXE       Trade             &tradeDone

// Record discarded supplies in the journal when the player confirms.

void TravelClass::DoDrop(HWND hDlg)
{
    char text[100], supply[40];
    char numStr[10];
    DropInfo di;

    di.item = -1;
    di.qty = 0;

    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)DropDlgProc, 240, (long)(void *)&di);

    if (di.item != -1) {

        memset(text, 0, sizeof text);
        memset(numStr, 0, sizeof numStr);
        if (usergame->PeopleCount() > 1)
            strcpy(text, OT_TEXT_PARTY_DROP);
        else
            strcpy(text, OT_TEXT_SOLO_DROP);
        itoa(di.qty, numStr, 10);
        strcat(text, numStr);
        strcat(text, " ");
        LoadString(Main::hInstance, 500 + di.item,
                   supply, sizeof supply - 1);
        strlwr(supply);
        if (di.qty == 1) {
            // Most plurals become singular by dropping the final s.
            if (di.item == bullet)
                strcpy(supply, OT_TEXT_AMMO_UNIT);
            else if (di.item == clothes)
                strcpy(supply, OT_TEXT_CLOTHING_UNIT);
            else if (di.item == food)
                strcpy(supply, OT_TEXT_FOOD_UNIT);
            else
                supply[strlen(supply) - 1] = 0;
        }
        strncat(text, supply, sizeof text - strlen(text) - 2);
        strcat(text, ".");
        trailLog->AddEntry((signed char *)text);
        UpdateConditions(hDlg);
    }

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Open the requested page of the guide using the support DLL.
//
// The travel commands return to the scene that launched them.
// When stopped at an undamaged landmark, that includes the
// landmark tune. A moving party uses the travel music instead.
//
// ProcessTrvCommand decides whether to start the clock again
// after the dialog has closed.
void TravelClass::DoGuideBook(HWND hDlg, int page)
{
    ShowModalDialog(Main::hSuppInst, hDlg, (DLGPROC)GuideDlgProc, 250, page);

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Offer a pace change and describe it in the journal.
//
// The steady pace needs no comparison with the previous setting.
// The other two settings use the direction of the change.

void TravelClass::DoPace(HWND hDlg)
{
    int which;
    char text1[100], text2[25];
    int oldPace;

    oldPace = usergame->GetPace();

    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)ChangePaceDlgProc, 244, (long)(void *)&which);
    if (which > -1) {
        ChangePace(hDlg, usergame->GetPace(), which);
        usergame->SetPace(which);
    }

    if (usergame->GetPace() != oldPace) {

        memset(text1, 0, sizeof text1);
        memset(text2, 0, sizeof text2);
        if (usergame->PeopleCount() > 1)
            strcpy(text1, OT_TEXT_PARTY_PACE);
        else
            strcpy(text1, OT_TEXT_SOLO_PACE);
        LoadString(Main::hInstance, IDS_PACE + usergame->GetPace(), text2, sizeof text2 - 1);
        strlwr(text2);
        strcat(text2, " pace.");
        if (usergame->GetPace() == steady) {
            strcat(text1, text2);
        } else if (usergame->GetPace() > oldPace) {
            strcat(text1, "more ");
            strcat(text1, text2);
        } else {
            strcat(text1, "less ");
            strcat(text1, text2);
        }
        trailLog->AddEntry((signed char *)text1);

            // Choose music using the new pace before resuming travel.
        if (Main::cdROMversion && Main::musicOn) {
            CloseMidi();
            SetTunes(hDlg);
        }
    }

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Offer a new ration level. A negative result means cancel.
//
// Keep the previous choice so reselecting it does not add another
// journal entry. The caption on the button starts with a capital
// letter. The same word appears in lower case inside the sentence
// written to the trail journal.

void TravelClass::DoRations(HWND hDlg)
{
    int which;
    int oldRations;
    char text1[100], text2[25];

    oldRations = usergame->GetRations();
    // The dialog stores the ration level in which. Cancel leaves it negative.
    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)ChangeRationsDlgProc,
                    243, (long)(void *)&which);
    if (which > -1) {
        ChangeRations(hDlg, usergame->GetRations(), which);
        usergame->SetRations(which);
    }

    if (usergame->GetRations() != oldRations) {

        memset(text1, 0, sizeof text1);
        memset(text2, 0, sizeof text2);
        if (usergame->PeopleCount() > 1)
            strcpy(text1, OT_TEXT_PARTY_RATIONS);
        else
            strcpy(text1, OT_TEXT_SOLO_RATIONS);
        LoadString(Main::hInstance, IDS_RATIONS + usergame->GetRations(),
                   text2, sizeof text2 - 1);
        strlwr(text2);
        strcat(text1, text2);
        strcat(text1, " portions.");
        trailLog->AddEntry((signed char *)text1);
    }

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Credit the part of the day already traveled before starting rest.
// A day in progress counts as one extra day on the wagon clock.
//
// The journal reports the number of days the player requested.

void TravelClass::DoRest(HWND hDlg)
{
    int daysToRest;
    signed char text[50];
    signed char numStr[4];

    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)RestDlgProc, 242, (long)(void *)&daysToRest);
    if (daysToRest > 0) {

        usergame->UpdateMiles(travelTics * 100 / travelTicsPerDay);
        if (travelTics > 1)
            // Count the unfinished day before the requested days.
            usergame->DowngradeWagonCondition(resting, daysToRest + 1);
        else
            usergame->DowngradeWagonCondition(resting, daysToRest);
        travelTics = 1;
        Continue(hDlg);

        // Use the party size to choose the journal voice.
        if (usergame->PeopleCount() > 1)
            strcpy(text, OT_TEXT_PARTY_REST);
        else
            strcpy(text, OT_TEXT_SOLO_REST);
        if (daysToRest > 1) {
            itoa(daysToRest, numStr, 10);
            strcat(text, numStr);
            strcat(text, " days.");
        } else
            // Use the singular form without a numeral.
            strcat(text, "a day.");
        trailLog->AddEntry(text);
    } else {
    }

    // Canceling leaves the wagon and journal unchanged. Restore
    // the tune if the party is still looking at a landmark.
    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Open the modeless party status window using a procedure instance
// that lasts until Cleanup. UpdateConditions posts changes to the
// window while travel continues.
void TravelClass::DoStatus(HWND hDlg)
{
    if (IsBadCodePtr(lpStatusDlgProc))
        // Reuse the procedure instance on later visits.
        lpStatusDlgProc = MakeProcInstance((DLGPROC)PartyStatusDlgProc,
                                           Main::hInstance);

    // The status window can stay open while the wagon moves.
    CreateDialog(Main::hInstance, MAKEINTRESOURCE(241),
                 hDlg, lpStatusDlgProc);

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// Pass the current speaker to the dialog, then select the next
// speaker for this landmark. Wrap back to the first one after
// the last conversation.
void TravelClass::DoTalk(HWND hDlg)
{
    ShowModalDialog(Main::hSuppInst, hDlg,
                    (DLGPROC)TalkDlgProc, 245, curTalker);
    curTalker = (curTalker + 1) % TalkersPerLandmark;
    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// TradeDlgProc sets tradeDone only when the exchange goes through.
// At that point the message buffer contains the journal entry and
// the displayed supplies need to be refreshed.
void TravelClass::DoTrade(HWND hDlg)
{
    int tradeDone;

    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)TradeDlgProc, 252, (long)(void *)&tradeDone);
    if (tradeDone) {
        trailLog->AddEntry(usermessage.GetFinishedMessage(firstperson));
        UpdateConditions(hDlg);
    }

    if (Main::musicOn && simState != simmoving)
        if (atLandmark && !usergame->GetWagonCondition())
            landmarkDisplay->PlayTune(hDlg);
}

// The travel dialog draws its own buttons. Each action has a bitmap
// for each of the three visual states. A disabled button uses the
// dim image when Windows requests a full repaint.
void TravelClass::DrawBtnDim(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnDim.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnDim.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnDim.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnDim.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnDim.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnDim.Display(hDC);
        break;
    case ID_STORE:
        storeBtnDim.Display(hDC);
        break;

    case ID_TRADE:
        tradeBtnDim.Display(hDC);
        break;
    case ID_TALK:
        talkBtnDim.Display(hDC);
        break;
    case ID_REST:
        restBtnDim.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnDim.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnDim.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnDim.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnDim.Display(hDC);
        break;
    // Both travel controls are dimmed during a river crossing.
    case ID_CONTINUE:
        continueBtnDim.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDim.Display(hDC);
        break;
    }
}

// A selection change can arrive without a full repaint. DrawBtn
// uses these pressed images while ODS_SELECTED is set, even for
// the pace and ration choices that share a position.
void TravelClass::DrawBtnDown(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnDown.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnDown.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnDown.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnDown.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnDown.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnDown.Display(hDC);
        break;
    case ID_STORE:
        storeBtnDown.Display(hDC);
        break;
    // The right column contains three actions, the current pace and Hunt.
    case ID_TRADE:
        tradeBtnDown.Display(hDC);
        break;
    case ID_TALK:
        talkBtnDown.Display(hDC);
        break;
    case ID_REST:
        restBtnDown.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnDown.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnDown.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnDown.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnDown.Display(hDC);
        break;
    // Pressing either control changes its image first. WM_COMMAND changes the simulation.
    case ID_CONTINUE:
        continueBtnDown.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDown.Display(hDC);
        break;
    }
}

// Draw the normal image when a button becomes visible or the
// player releases it. The IDs are control numbers. Init has already
// loaded the matching resource into each bitmap object.
void TravelClass::DrawBtnUp(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnUp.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnUp.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnUp.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnUp.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnUp.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnUp.Display(hDC);
        break;
    case ID_STORE:
        storeBtnUp.Display(hDC);
        break;
    // Only the visible pace needs repainting. The three controls share a position.
    case ID_TRADE:
        tradeBtnUp.Display(hDC);
        break;
    case ID_TALK:
        talkBtnUp.Display(hDC);
        break;
    case ID_REST:
        restBtnUp.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnUp.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnUp.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnUp.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnUp.Display(hDC);
        break;
    // DrawBtn chooses the dim image instead if the command was disabled during the press.
    case ID_CONTINUE:
        continueBtnUp.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnUp.Display(hDC);
        break;
    }
}

// Change the state of a travel button.
//
// The caller passes a redraw flag along with the requested state.
// The CD leaves repainting to Windows and the owner-draw handler.
// The third argument remains part of the calling convention.
void TravelClass::EnableButton(HWND hButton, int enable, int redraw)
{

    // EnableWindow can send messages to the control. Avoid a
    // second notification when it already has the requested state.
    if ((enable && !IsWindowEnabled(hButton)) ||
        (!enable && IsWindowEnabled(hButton)))
        EnableWindow(hButton, enable);

    // For the pace and ration groups, only the visible button
    // reaches this method. ChangePace and ChangeRations switch
    // between the hidden alternatives with ShowWindow.

}

// Estimate the current position between the last mileage update
// and the next landmark. Clamp the distance at both ends, so the
// map cannot advance past a stop while the clock catches up.
void TravelClass::EstimateDistance(int *estMilesToNextLandmark, int *estMileMark)
{
    int milesTo;

    milesTo = usergame->MilesToNextLandmark();
    if (milesTo < 0)
        milesTo = 0;

    // Scale today's mileage by the fraction of travel time used.
    *estMilesToNextLandmark = milesTo -
        usergame->GetMilesToday() * travelTics / travelTicsPerDay;
    if (*estMilesToNextLandmark < 0)
        *estMilesToNextLandmark = 0;

    *estMileMark = usergame->GetTotalMiles() + (milesTo - *estMilesToNextLandmark);
}

// The dialog receives the fork number in which and writes the
// selected route back into the same word. Its template identifies
// the Green River, The Dalles or the final choice of route.
int TravelClass::GetRoute(HWND hDlg)
{
    int which;
    unsigned int dlgTemplate;

    if (landmark->GetNextLandmark(1) == green_river) {
        dlgTemplate = 231;
        which = 1;
    } else if (landmark->GetNextLandmark(1) == dalles) {
        dlgTemplate = 232;
        which = 2;
    } else {
        dlgTemplate = 233;
        which = 3;
    }
    ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)ChooseRouteDlgProc,
                    dlgTemplate, (long)(void *)&which);

    return which;
}

// End the crossing animation and report the outcome. The message
// box addresses the player, while the journal describes the same
// event in the first person.
void TravelClass::HandleRiverCrossingResults(HWND hDlg)
{
    HDC hDC;
    int estMilesToLandmark;
    int estMileMark;

    riverCrossing->Stop();

    wagonState = wagonmoving;
    SetButtons(hDlg, 1);
    // Address the player directly in the message box.
    OTMessageBox(hDlg, usermessage.GetFinishedMessage(secondperson),
                 (const signed char *)"River Crossing", 0);
    trailLog->AddEntry(usermessage.GetFinishedMessage(firstperson));
    delete riverCrossing;
    riverCrossing = 0;

    EstimateDistance(&estMilesToLandmark, &estMileMark);

    hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    trottyOx->Display(hDC, trailTics, travelTics, travelTicsPerDay,
                      timeOfDay, currentevent.eventID);
    map->Display(hDlg, hDC, estMileMark);
    ReleaseDC(hDlg, hDC);

    // Restore the File, Edit, Game and Help menus.
    EnableMenuItem(GetMenu(GetParent(hDlg)), 0, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 1, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 2, MF_BYPOSITION | MF_ENABLED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 3, MF_BYPOSITION | MF_ENABLED);
    DrawMenuBar(GetParent(hDlg));
}

// SetDlgControl positions each button in client pixels. The ration and
// pace buttons share a position within each group. Only one is visible.

// Build the travel screen around the current journey record.

void TravelClass::Init(HINSTANCE hInstance, HWND hDlg)
{

    // Clear the shutdown flag left by a previous travel dialog.
    shutDown = 0;

    // Begin each counter one tick into its interval.
    tics = trailTics = travelTics = 1;

    // A new travel window has no active sequencer.
    midi_playing = 0;

    // Each display reads its dimensions from a separate descriptor.
    trailLog = new LogClass(hInstance, hDlg, 4001);
    landmarkDisplay = new LandmarkDisplay(hInstance, hDlg, 4000);
    map = new MapClass(hInstance, 4002);
    trottyOx = new TrottyOxClass(hInstance, hDlg, 4007);
    riverCrossing = 0;

    // The background spans the whole interior of the dialog.
    background.LoadRes(Main::hInstance, 10004);

    // Each group of three contains the normal, pressed and dim images.
    dropBtnUp.LoadRes(hInstance, 4100);
    dropBtnDown.LoadRes(hInstance, 4101);
    dropBtnDim.LoadRes(hInstance, 4102);
    guideBtnUp.LoadRes(hInstance, 4103);
    guideBtnDown.LoadRes(hInstance, 4104);
    guideBtnDim.LoadRes(hInstance, 4105);
    statusBtnUp.LoadRes(hInstance, 4106);
    statusBtnDown.LoadRes(hInstance, 4107);
    statusBtnDim.LoadRes(hInstance, 4108);
    fillingBtnUp.LoadRes(hInstance, 4109);
    fillingBtnDown.LoadRes(hInstance, 4110);
    fillingBtnDim.LoadRes(hInstance, 4111);
    meagerBtnUp.LoadRes(hInstance, 4112);
    meagerBtnDown.LoadRes(hInstance, 4113);
    meagerBtnDim.LoadRes(hInstance, 4114);
    bareBonesBtnUp.LoadRes(hInstance, 4115);
    bareBonesBtnDown.LoadRes(hInstance, 4116);
    bareBonesBtnDim.LoadRes(hInstance, 4117);
    storeBtnUp.LoadRes(hInstance, 4118);
    storeBtnDown.LoadRes(hInstance, 4119);
    storeBtnDim.LoadRes(hInstance, 4120);

    if (usergame->GetRations() != filling)
        ShowWindow(GetDlgItem(hDlg, ID_FILLING), SW_HIDE);
    if (usergame->GetRations() != meager)
        ShowWindow(GetDlgItem(hDlg, ID_MEAGER), SW_HIDE);
    if (usergame->GetRations() != barebones)
        ShowWindow(GetDlgItem(hDlg, ID_BARE_BONES), SW_HIDE);

    tradeBtnUp.LoadRes(hInstance, 4121);
    tradeBtnDown.LoadRes(hInstance, 4122);
    tradeBtnDim.LoadRes(hInstance, 4123);
    talkBtnUp.LoadRes(hInstance, 4124);
    talkBtnDown.LoadRes(hInstance, 4125);
    talkBtnDim.LoadRes(hInstance, 4126);
    restBtnUp.LoadRes(hInstance, 4127);
    restBtnDown.LoadRes(hInstance, 4128);
    restBtnDim.LoadRes(hInstance, 4129);
    steadyBtnUp.LoadRes(hInstance, 4130);
    steadyBtnDown.LoadRes(hInstance, 4131);
    steadyBtnDim.LoadRes(hInstance, 4132);
    strenuousBtnUp.LoadRes(hInstance, 4133);
    strenuousBtnDown.LoadRes(hInstance, 4134);
    strenuousBtnDim.LoadRes(hInstance, 4135);
    gruelingBtnUp.LoadRes(hInstance, 4136);
    gruelingBtnDown.LoadRes(hInstance, 4137);
    gruelingBtnDim.LoadRes(hInstance, 4138);
    huntBtnUp.LoadRes(hInstance, 4139);
    huntBtnDown.LoadRes(hInstance, 4140);
    huntBtnDim.LoadRes(hInstance, 4141);

    if (usergame->GetPace() != steady)
        ShowWindow(GetDlgItem(hDlg, ID_STEADY), SW_HIDE);
    if (usergame->GetPace() != strenuous)
        ShowWindow(GetDlgItem(hDlg, ID_STRENUOUS), SW_HIDE);
    if (usergame->GetPace() != grueling)
        ShowWindow(GetDlgItem(hDlg, ID_GRUELING), SW_HIDE);

    continueBtnUp.LoadRes(hInstance, 4142);
    continueBtnDown.LoadRes(hInstance, 4143);
    continueBtnDim.LoadRes(hInstance, 4144);
    timeoutBtnUp.LoadRes(hInstance, 4145);
    timeoutBtnDown.LoadRes(hInstance, 4146);
    timeoutBtnDim.LoadRes(hInstance, 4147);

    // Position just the visible ration and pace choices in their slots.
    SetDlgControl(hDlg, ID_DROP, 5, 12);
    SetDlgControl(hDlg, ID_GUIDE, 5, 96);
    SetDlgControl(hDlg, ID_STATUS, 5, 180);
    if (usergame->GetRations() == filling)
        SetDlgControl(hDlg, ID_FILLING, 5, 264);
    else if (usergame->GetRations() == meager)
        SetDlgControl(hDlg, ID_MEAGER, 5, 264);
    else
        SetDlgControl(hDlg, ID_BARE_BONES, 5, 264);
    SetDlgControl(hDlg, ID_STORE, 5, 348);

    SetDlgControl(hDlg, ID_TRADE, 574, 12);
    SetDlgControl(hDlg, ID_TALK, 574, 96);
    SetDlgControl(hDlg, ID_REST, 574, 180);
    if (usergame->GetPace() == steady)
        SetDlgControl(hDlg, ID_STEADY, 574, 264);
    else if (usergame->GetPace() == strenuous)
        SetDlgControl(hDlg, ID_STRENUOUS, 574, 264);
    else
        SetDlgControl(hDlg, ID_GRUELING, 574, 264);
    SetDlgControl(hDlg, ID_HUNT, 574, 348);

    SetDlgControl(hDlg, ID_CONTINUE, 67, 210);
    SetDlgControl(hDlg, ID_TIMEOUT, 216, 210);

    // The central panel holds the thermometer and weather icon.
    conditionsPanel.LoadRes(hInstance, 4010);

    // All weather images reuse the placement from resource 4250.
    for (int i = 0; i < 12; ++i) {
        weatherDIBs[i].LoadRes(hInstance, 4250);
        weatherDIBs[i].LoadDIB(hInstance, 15601 + i, 0, 0, 0, 0);
    }
    thermDIB.LoadRes(hInstance, 4251);

    // Recalculate the mileage for this party without advancing time.
    usergame->UpdateMiles(0);

    // A stopped party can still be on the trail.
    simState = simstopped;
    wagonState = wagonmoving;
    SetButtons(hDlg, 1);
    eventInProgress = 0;
    checkOutcome = 0;
    curTalker = 0;
    if (!usergame->MilesToNextLandmark()) {
        atLandmark = 1;

        if (Main::musicOn && simState != simmoving)
            landmarkDisplay->PlayTune(hDlg);
    } else {
        atLandmark = 0;
    }
    timeOfDay = earlyAM;
    UpdateTicCounts();

    // Install both the large scene and its approaching silhouette.
    landmarkDisplay->Set(landmark->GetSceneID(), landmark->GetName(), 0);
    trottyOx->SetLandmark(Main::hSuppInst, landmark->GetLittleBmpID());
    UpdateConditions(hDlg);
    trailLog->AddEntry(usermessage.GetFinishedMessage(firstperson));

    // The modeless windows are created on demand. Their procedure
    // instances start out empty and are released by Cleanup.
    //
    // Timer 4900 requests a message every 50 milliseconds. Once the
    // dialog is visible, TravelDlgProc uses those messages to advance
    // the clock and animate the wagon. The timer also runs at a stop,
    // so creating it here does not itself start travel.
    //
    // SetButtons reads the stopped state established above.

    lpGBDlgProc = 0;
    lpStatusDlgProc = 0;
    hTimer = SetTimer(hDlg, 4900, 50, 0);
    SetButtons(hDlg, 0);
}

// Choose a crossing method and run any waiting days before starting
// the river animation. The player can reconsider after waiting.
// Return one when the river scene takes over, or zero if the player
// cancels and leaves the party at the river.

int TravelClass::InitRiverCrossing(HWND hDlg)
{
    short method = 0;
    int days;
    UINT dlgTemplate;
    HDC hDC;

    // Disable travel commands before opening the first dialog.
    simState = simsuspended;
    wagonState = setuprivercrossing;
    SetButtons(hDlg, 1);

    // Keep the menu bar unavailable throughout setup and animation.
    EnableMenuItem(GetMenu(GetParent(hDlg)), 0, MF_BYPOSITION | MF_GRAYED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 1, MF_BYPOSITION | MF_GRAYED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 2, MF_BYPOSITION | MF_GRAYED);
    EnableMenuItem(GetMenu(GetParent(hDlg)), 3, MF_BYPOSITION | MF_GRAYED);
    DrawMenuBar(GetParent(hDlg));
    do {

        // A new day at the river can change the displayed conditions.
        UpdateConditions(hDlg);

        // Choose a dialog containing only the available paid services.
        if (landmark->FerryAvail() && landmark->GuideAvail())
            dlgTemplate = kFerryOrGuide;
        else if (landmark->FerryAvail())
            dlgTemplate = kFerryOnly;
        else if (landmark->GuideAvail())
            dlgTemplate = kGuideOnly;
        else
            dlgTemplate = kNoAssistance;
        if (!ShowModalDialog(Main::hInstance, hDlg, (DLGPROC)RiverMethodDlgProc,
                             dlgTemplate, (long)(void *)&method)) {

            wagonState = wagonmoving;
            Stop(hDlg);
            UpdateConditions(hDlg);
            EnableMenuItem(GetMenu(GetParent(hDlg)), 0, MF_BYPOSITION | MF_ENABLED);
            EnableMenuItem(GetMenu(GetParent(hDlg)), 1, MF_BYPOSITION | MF_ENABLED);
            EnableMenuItem(GetMenu(GetParent(hDlg)), 2, MF_BYPOSITION | MF_ENABLED);
            EnableMenuItem(GetMenu(GetParent(hDlg)), 3, MF_BYPOSITION | MF_ENABLED);
            DrawMenuBar(GetParent(hDlg));
            return 0;
        }

        // A result of -1 asks for another choice. Positive values count days.
        days = SetupRiverCrossing(hDlg, method);
        while (days > 0) {
            usergame->DowngradeWagonCondition(waiting, 1);
            UpdateConditions(hDlg);
            WaitAtRiver(hDlg);

            // Charge a day of supplies without traveling any miles.
            usergame->ANewDay(0);
            --days;
            landmarkDisplay->Set(landmark->GetSceneID(),
                                 landmark->GetName(), 1);
            DisplayOxBoxCondition(hDlg);
        }
    } while (days == -1 || method == waitandsee);

    // The wait is over. Here days counts time lost in the crossing.
    // The result selects the animation before the travel timer
    // begins advancing it.
    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));
    if ((days = DoRiverCrossing(hDlg)) > 0)
        usergame->DowngradeWagonCondition(delayed, days);

    riverCrossing = new RiverCrossClass(hDlg, method, crossinganimation);
    Main::working = 0;
    SetCursor(LoadCursor(0, IDC_ARROW));

    tics = trailTics = travelTics = 1;
    atLandmark = 0;

    // The far bank is the start of the next leg.
    usergame->UpdateLandmark(0);
    trottyOx->SetLandmark(Main::hSuppInst, landmark->GetLittleBmpID());
    landmarkDisplay->Hide();
    landmarkDisplay->Set(landmark->GetSceneID(), landmark->GetName(), 0);

    // Resume the clock with the crossing still on screen.
    wagonState = rivercrossing;
    simState = simmoving;
    UpdateConditions(hDlg);

    // Draw the initial frame without waiting for a timer message.
    hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    riverCrossing->Display(hDC, trailTics);
    ReleaseDC(hDlg, hDC);

    return 1;
}

// Test whether mileage can advance on this tick. A party can
// spend time at a landmark, resting or in the river without
// making any progress on the map.
int TravelClass::OnTheTrail()
{
    if (atLandmark == 0 &&
        usergame->GetWagonCondition() == 0 &&
        wagonState != rivercrossing &&
        simState != simstopped &&  // A suspended trip still counts.
        travelTics < travelTicsPerDay)
        return 1;
    else
        return 0;
}

// At a landmark the wagon remains out of view. Restart the clock
// to count down the rest days and enable the appropriate buttons.

int TravelClass::RestAtLandmark(HWND hDlg)
{

    simState = simmoving;
    SetButtons(hDlg, 1);
    return 0;
}

// Restore the landmark tune when a dialog closes. The wagon must
// be ready to travel and the selected MCI or MIDI device idle.
// The caller handles restarting travel separately.
void TravelClass::Resume(HWND hDlg)
{

    if (atLandmark && Main::musicOn && simState != simmoving) {
        if (!usergame->GetWagonCondition()) {
            if ((Main::cdROMversion && !mci_playing) ||
                (!Main::cdROMversion && !midi_playing))
                landmarkDisplay->PlayTune(hDlg);
        }
    }
}

// Refresh the controls for the current travel and crossing states.
//
// EnableWindow can dispatch messages. Read the pace and rations
// again after changing the preceding controls, then update just
// the visible button in each group.
void TravelClass::SetButtons(HWND hDlg, int redraw)
{
    // A river crossing locks both action columns, including the current pace and ration.
    if (wagonState == rivercrossing || wagonState == setuprivercrossing) {
        EnableButton(GetDlgItem(hDlg, ID_DROP), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_STATUS), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_GUIDE), 0, redraw);
        if (usergame->GetRations() == filling) {
            EnableButton(GetDlgItem(hDlg, ID_FILLING), 0, redraw);
        } else if (usergame->GetRations() == meager)
            EnableButton(GetDlgItem(hDlg, ID_MEAGER), 0, redraw);
        else
            EnableButton(GetDlgItem(hDlg, ID_BARE_BONES), 0, redraw);
        // The second column contains the pace button and three ways to spend time in camp.
        EnableButton(GetDlgItem(hDlg, ID_TALK), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_TRADE), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_REST), 0, redraw);
        if (usergame->GetPace() == steady) {
            EnableButton(GetDlgItem(hDlg, ID_STEADY), 0, redraw);
        } else if (usergame->GetPace() == strenuous)
            EnableButton(GetDlgItem(hDlg, ID_STRENUOUS), 0, redraw);
        else
            EnableButton(GetDlgItem(hDlg, ID_GRUELING), 0, redraw);

        // Outside a crossing the same actions become available again.
    } else {
        EnableButton(GetDlgItem(hDlg, ID_DROP), 1, redraw);
        EnableButton(GetDlgItem(hDlg, ID_STATUS), 1, redraw);
        EnableButton(GetDlgItem(hDlg, ID_GUIDE), 1, redraw);
        if (usergame->GetRations() == filling) {
            EnableButton(GetDlgItem(hDlg, ID_FILLING), 1, redraw);
        } else if (usergame->GetRations() == meager)
            EnableButton(GetDlgItem(hDlg, ID_MEAGER), 1, redraw);
        else
            EnableButton(GetDlgItem(hDlg, ID_BARE_BONES), 1, redraw);
        // Only one of the three pace controls is visible at a time.
        EnableButton(GetDlgItem(hDlg, ID_TALK), 1, redraw);
        EnableButton(GetDlgItem(hDlg, ID_TRADE), 1, redraw);
        EnableButton(GetDlgItem(hDlg, ID_REST), 1, redraw);
        if (usergame->GetPace() == steady) {
            EnableButton(GetDlgItem(hDlg, ID_STEADY), 1, redraw);
        } else if (usergame->GetPace() == strenuous)
            EnableButton(GetDlgItem(hDlg, ID_STRENUOUS), 1, redraw);
        else
            EnableButton(GetDlgItem(hDlg, ID_GRUELING), 1, redraw);
    }

    // Handle the hunting button separately. The crossing state
    // can have changed while the other controls were being enabled.

    if (
        wagonState == rivercrossing ||
        wagonState == setuprivercrossing)
        EnableButton(GetDlgItem(hDlg, ID_HUNT), 0, redraw);
    else
        EnableButton(GetDlgItem(hDlg, ID_HUNT), 1, redraw);

    // Only a stopped or suspended party can enter a store.
    if ((simState == simstopped || simState == simsuspended) &&
        atLandmark &&
        (landmark->GetLandmarkType() == fort ||
         usergame->GetNextLandmark() == independence))
        // Independence has a store even though it is not a fort.
        EnableButton(GetDlgItem(hDlg, ID_STORE), 1, redraw);
    else
        EnableButton(GetDlgItem(hDlg, ID_STORE), 0, redraw);

    // Neither Continue nor Time Out can interrupt a river crossing.
    if (wagonState == setuprivercrossing || wagonState == rivercrossing) {
        EnableButton(GetDlgItem(hDlg, ID_CONTINUE), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_TIMEOUT), 0, redraw);
    } else if (simState == simstopped) {
        EnableButton(GetDlgItem(hDlg, ID_CONTINUE), 1, redraw);
        EnableButton(GetDlgItem(hDlg, ID_TIMEOUT), 0, redraw);
    } else {
        EnableButton(GetDlgItem(hDlg, ID_CONTINUE), 0, redraw);
        EnableButton(GetDlgItem(hDlg, ID_TIMEOUT), 1, redraw);
    }
}

// Select the travel tune by pace. The CD still makes these calls
// even though the MIDI entry points in MCIWRAP.CPP return
// immediately in this edition.
void TravelClass::SetTunes(HWND hDlg)
{
    if (!Main::cdROMversion)
        return;

    if (usergame->GetPace() == steady) {
        OpenMidi(hDlg, (signed char *)"steady.mid");
    } else if (usergame->GetPace() == strenuous)
        OpenMidi(hDlg, (signed char *)"stren.mid");
    else
        OpenMidi(hDlg, (signed char *)"grueling.mid");

}

// Stop the clock and refresh both buttons and status fields.
// Repeated stop requests leave the current display alone.

void TravelClass::Stop(HWND hDlg)
{
    if (simState == simstopped)
        // Leave a stopped landmark and its audio alone.
        return;

    simState = simstopped;
    SetButtons(hDlg, 1);

    if (midi_playing)
        StopMidi();
    if (Main::cdROMversion)
        CloseMCI();
    else if (midi_playing)
        CloseMidi();
    UpdateConditions(hDlg);
}

// Pause for a command or event. Preserve a deliberate stop so
// closing a dialog cannot start the wagon by itself.

void TravelClass::Suspend(HWND hDlg)
{
    if (simState != simstopped)
        simState = simsuspended;
    if (Main::cdROMversion)
        StopMidi();
}

// Process one tick of the running simulation.
//
// Three counters have different roles.
//
//     tics         Timer messages, including time spent stopped.
//     trailTics    Progress through the current phase or wait.
//     travelTics   Distance covered in the current travel day.
//
// Estimate the position before changing phases. A transition into
// night can leave the scene animated while the remaining travel
// time has already run out.
void TravelClass::Update(HWND hDlg)
{
    int estMilesToNextLandmark;
    int estMileMark;

    UpdateTicCounts();

    // Use the current settings, which may have changed in a dialog.
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);

    // During a crossing the river animation owns the route transition.
    if (atLandmark == 0 &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        travelTics < travelTicsPerDay) {
        CheckLocation(hDlg, &estMilesToNextLandmark);
    }

    // CheckLocation may have set atLandmark. The Barlow road
    // posts an arrival directly to the valley window, bypassing
    // the usual landmark display.
    if (atLandmark &&
        wagonState != rivercrossing &&
        wagonState != setuprivercrossing &&
        !usergame->GetWagonCondition() &&
        travelTics < travelTicsPerDay) {

        if (landmark->GetLandmarkID() != barlow_toll_road)
            ArrivedAtLandmark(hDlg);

        // The next timer message will see the stopped state.
    } else {

        if (wagonState == rivercrossing) {
            UpdateRiverCrossing(hDlg);
        } else {
            if ((usergame->GetWagonCondition() & resting) || (usergame->GetWagonCondition() & delayed)) {
                UpdateWaitDay(hDlg);
            } else if (timeOfDay < 2)
                UpdateHalfDay(hDlg);
            else
                // Sunset and night use the shorter timer.
                UpdateHalfNight(hDlg);
        }
    }

    if (OnTheTrail() != 0) {
        if (++travelTics >= travelTicsPerDay)
            // The wagon has reached its camping time.
            UpdateConditions(hDlg);
    }
    ++trailTics;

    // A phase change can have stopped travel since the first test.
    if (OnTheTrail() != 0 && ticsPerMile > 0)
        map->Update(hDlg, estMileMark);
}

// Refresh the conditions panel and the text fields beside the map.
//
// Compare each new caption with its current window text before
// asking Windows to redraw it. The two graphics are drawn directly
// into the dialog. An open party status window gets a separate
// notification after the fields are current.
void TravelClass::UpdateConditions(HWND hDlg)
{
    signed char text[40];
    signed char oldText[40];

    // The simulated date changes at the start of a new day.
    strncpy(text, usergame->SimTime.GetDate(), sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_DATE), oldText, sizeof oldText - 1);
    if (strcmp(text, oldText))
        SetWindowText(GetDlgItem(hDlg, ID_DATE),
                      usergame->SimTime.GetDate());

    // Both images use the game palette.
    HDC hDC = GetDC(hDlg);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);
    DisplayTherm(hDC);
    DisplayWeather(hDC);
    ReleaseDC(hDlg, hDC);

    // The destination caption starts with the word To.
    int miles;
    memset(text, 0, sizeof text);
    strcpy(text, "To ");
    LoadString(Main::hSuppInst, landmark->GetShortName(),
               text + 3, sizeof text - 5);
    strcat(text, ":");
    GetWindowText(GetDlgItem(hDlg, ID_DESTINATION), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_DESTINATION), text);
    memset(text, 0, sizeof text);
    miles = usergame->MilesToNextLandmark();
    if (miles < 0)
        miles = 0;
    itoa(miles, text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_MILES_TO_GO), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_MILES_TO_GO), text);

    // The total reflects the mileage already credited to the journey.
    memset(text, 0, sizeof text);
    itoa(usergame->GetTotalMiles(), text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_MILES_TRAVELED), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_MILES_TRAVELED), text);

    // Count both stored food and perishables.
    memset(text, 0, sizeof text);
    itoa(usergame->GetFood() + usergame->GetPerishableFood(), text, 10);
    GetWindowText(GetDlgItem(hDlg, ID_FOOD), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_FOOD), text);

    // The group health rating selects a string from the health table.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_GROUP_HEALTH + usergame->GetGroupHealthID(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_HEALTH), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_HEALTH), text);

    // Ration values index the same names used for the journal.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_RATIONS + usergame->GetRations(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_RATIONS), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_RATIONS), text);

    // The pace setting also has a matching group of captions.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, IDS_PACE + usergame->GetPace(),
               text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_PACE), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_PACE), text);

    // The game supplies a string ID for the current weight category.
    memset(text, 0, sizeof text);
    LoadString(Main::hInstance, usergame->GetWagonWeightStr(), text, sizeof text - 1);
    GetWindowText(GetDlgItem(hDlg, ID_WEIGHT), oldText, sizeof oldText - 1);
    if (strcmp(oldText, text))
        SetWindowText(GetDlgItem(hDlg, ID_WEIGHT), text);
    // A stop takes priority over the wagon flags. Once the
    // travel day ends, Camping takes priority over Waiting.
    memset(text, 0, sizeof text);
    if (simState != simstopped) {
        if (usergame->GetWagonCondition() & resting)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Resting");
        else if (usergame->GetWagonCondition() & delayed)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Delayed");
        else if (travelTics >= travelTicsPerDay)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Camping");
        else if (usergame->GetWagonCondition() & waiting)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Waiting");
        else if (wagonState == wagonmoving)
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Moving");
        else
            // The remaining wagon states belong to the river.
            SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "River-crossing");
    } else
        SetWindowText(GetDlgItem(hDlg, ID_WAGON_STATE), "Stopped");

    // Modeless status updates run after the current message.
    if (IsWindow(Main::hNonModalChild2))
        PostMessage(Main::hNonModalChild2, OTM_REFRESH_STATUS, 0, 0L);
}

// Advance at the midpoint of the day and again at sunset.
//
// Only the midday transition generates events here. After that
// transition reset the phase counter so the afternoon gets a full
// half day of its own.
int TravelClass::UpdateHalfDay(HWND hDlg)
{

    if (trailTics % ticsPerHalfDay == 0) {
        ++timeOfDay;
        if (timeOfDay == 1) {
            GenerateRandomEvents(hDlg, timeOfDay);
            trailTics = 1;
        }
        UpdateConditions(hDlg);
    }
    return 0;
}

// The first night transition checks for events. The next one
// credits the fraction of the day spent traveling and starts a
// new morning at the current location.
int TravelClass::UpdateHalfNight(HWND hDlg)
{
    if (trailTics % ticsPerHalfNight == 0) {
        ++timeOfDay;
        if (timeOfDay == night) {
            GenerateRandomEvents(hDlg, timeOfDay);
        } else if (timeOfDay > night) {
            usergame->ANewDay(travelTics * 100 / travelTicsPerDay);
            timeOfDay = earlyAM;
            GenerateRandomEvents(hDlg, timeOfDay);
            tics = travelTics = 1;
            DisplayOxBoxCondition(hDlg);
        }
        trailTics = 1;
        UpdateConditions(hDlg);
    }
    return 0;
}

// At the end of the animation apply the result before checking
// for survivors. Only a surviving party can receive a new event.
// A party with no survivors returns to the main window for the death dialog.
int TravelClass::UpdateRiverCrossing(HWND hDlg)
{

    if (trailTics % ticsPerRiverCrossing == 0) {
        Stop(hDlg);
        HandleRiverCrossingResults(hDlg);

        if (!usergame->PeopleCount()) {
            PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0L);
        } else {

            GenerateRandomEvents(hDlg, 0);
            travelTics = trailTics = 1;
        }
    }
    return 0;
}

// Convert simulation speed and pace into timer intervals.
//
// Waiting days and river animations have fixed durations. For
// ordinary travel, the speed setting scales the daylight period
// and the two night phases. Pace determines how much of the
// first night phase the party can use for travel.
void TravelClass::UpdateTicCounts()
{

    ticsPerWaitDay = 25;
    ticsPerRiverCrossing = 110;

    // Each WM_TIMER interval represents 50 milliseconds.
    ticsPerHalfDay = Main::simSpeed * 500 / 50;

    // The sunset transition lasts three times as long as the
    // second half of the night. Update recalculates this interval
    // on each tick, including the first tick of a new phase.
    if (timeOfDay <= 2)
        ticsPerHalfNight = Main::simSpeed * 9;
    else
        ticsPerHalfNight = Main::simSpeed * 3;

    // A steady party stops at sunset. Faster parties travel later.
    if (usergame->GetPace() == steady)
        // Use both daylight intervals and none of the night.
        travelTicsPerDay = ticsPerHalfDay * 2;
    else if (usergame->GetPace() == strenuous)
        travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight / 4;
    else
        travelTicsPerDay = 2 * ticsPerHalfDay + ticsPerHalfNight;

    // At the start of a journey, use a twenty-mile day.
    if (usergame->GetMilesToday() == 0)
        ticsPerMile = travelTicsPerDay / 20;
    else
        ticsPerMile = travelTicsPerDay / usergame->GetMilesToday();
}

// Spend a full day resting or delayed. Run the midday, night and
// morning events in order. When the delay ends, a party at a
// landmark waits for the player to choose whether to continue.
int TravelClass::UpdateWaitDay(HWND hDlg)
{

    if (trailTics % ticsPerWaitDay == 0) {
        GenerateRandomEvents(hDlg, midday);
        GenerateRandomEvents(hDlg, night);
        usergame->ANewDay(travelTics * 100 / travelTicsPerDay);
        GenerateRandomEvents(hDlg, earlyAM);
        landmarkDisplay->Set(landmark->GetSceneID(),
                             landmark->GetName(), 1);
        DisplayOxBoxCondition(hDlg);
        tics = travelTics = trailTics = 1;
        timeOfDay = midday;
        if (!usergame->GetWagonCondition()) {

            if (atLandmark) {

                eventInProgress = 0;
                Stop(hDlg);
            } else {
                if (Main::cdROMversion && Main::musicOn) {
                    if (midi_playing)
                        PlayMidi(-1L);
                    else {
                        CloseMCI();

                        PlayMidi(0);
                    }
                }
            }
        }
        UpdateConditions(hDlg);
    }
    return 0;
}

// Wait two seconds for one day at the river. This loop polls the
// multimedia clock directly while the normal travel simulation
// is suspended.
int TravelClass::WaitAtRiver(HWND hDlg)
{
    unsigned long startTime, elapsedTime;
    int exiting = 0;

    // No message can change exiting during this loop.
    // The original initializes exiting but always waits the full interval.
    startTime = (long)timeGetTime();
    tics = 1;
    while ((elapsedTime = timeGetTime() - startTime) < 2000) {
        if (elapsedTime % 200 == 0) {
            ++tics;

            // Several passes can observe the same millisecond.
            CycleColors();
        }
    }

    // The return value is independent of the number of ticks.
    return 0;
}
void DrawBtn(HWND hDlg, LPDRAWITEMSTRUCT dis, UINT id);
void InitTravelDlg(HWND hDlg);
void PaintTravelDlg(HWND hDlg);
long ProcessTrvCommand(HWND hDlg, unsigned int wParam, long lParam);

int far pascal TravelDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    // Events suspend the clock while their dialog is open. Save
    // the state so an event cannot restart a deliberate stop.
    int oldSimState;

    // This procedure owns the travel object. Handle painting and
    // timer messages here, and let ProcessTrvCommand deal with the
    // individual controls after filtering journal notifications.
    switch (iMsg) {
    case MM_MCINOTIFY:
        // Only the sequencer device can request a restart here.
        if (wParam == MCI_NOTIFY_SUCCESSFUL &&
            LOWORD(lParam) == midi_open.wDeviceID) {

            if (Main::cdROMversion && midi_playing && Main::musicOn) {
                CloseMCI();
                PlayMidi(0);
            }
        }
        return 1;
    case WM_INITDIALOG:

        // This window supplies its own accelerators. The parent gets
        // the ordinary application table back on WM_DESTROY.
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        HideCaret(0);
        Main::hAccelerators = 0;
        InitTravelDlg(hDlg);
        break;
    case WM_DESTROY:

        CloseMidi();
        if (Main::cdROMversion)
            CloseMCI();
        if (IsWindow(Main::hNonModalChild1))
            DestroyWindow(Main::hNonModalChild1);
        if (IsWindow(Main::hNonModalChild2))
            DestroyWindow(Main::hNonModalChild2);
        traveling->Cleanup();
        delete traveling;

        Main::hAccelerators = LoadAccelerators(Main::hInstance, "OTHOTKEYS");
        return 1;
    case WM_SETCURSOR:

        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return 1;
        } else {
            if ((int)LOWORD(lParam) == HTERROR &&
                HIWORD(lParam) == WM_LBUTTONDOWN) {
                MessageBeep(0);
            } else if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return 1;
            } else
                break;
        }
    case WM_ERASEBKGND:

        // Display draws the background and the foreground together.
        return 1;
    case WM_CTLCOLOR:

        // The control supplies its own device context in wParam.
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SelectObject(wParam, Main::hFont);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) == CTLCOLOR_STATIC) {
            SetBkMode(wParam, TRANSPARENT);
            UINT id = GetWindowWord(LOWORD(lParam), GWW_ID);
            switch (id) {
            case ID_DATE:
            case 4202:
            case 4203:
                SelectObject(wParam, Main::hFont);
                break;
            case ID_FOOD:
                if (usergame->GetTotalFood() < 100) {
                    SetTextColor(wParam, RGB(255, 0, 0));
                    SelectObject(wParam, Main::hFont);
                } else {
                    SetTextColor(wParam, 0);
                    SelectObject(wParam, Main::hSmallFont);
                }
                break;
            case ID_HEALTH:
                if (usergame->GetGroupHealthID() == verypoorhealth) {
                    SetTextColor(wParam, RGB(255, 0, 0));
                    SelectObject(wParam, Main::hFont);
                } else {
                    SetTextColor(wParam, 0);
                    SelectObject(wParam, Main::hSmallFont);
                }
                break;
            case ID_WEIGHT:
                if (usergame->GetWagonWeight() > 3000) {
                    SetTextColor(wParam, RGB(255, 0, 0));
                    SelectObject(wParam, Main::hFont);
                } else {
                    SetTextColor(wParam, 0);
                    SelectObject(wParam, Main::hSmallFont);
                }
                break;
            case ID_WAGON_STATE:
                if (traveling->simState == simstopped) {
                    SetTextColor(wParam, 0);
                    SelectObject(wParam, Main::hFont);
                } else {
                    SetTextColor(wParam, 0);
                    SelectObject(wParam, Main::hSmallFont);
                }
                break;
            default:
                SelectObject(wParam, Main::hSmallFont);
            }
            return Main::hBackBrush;
        } else if (HIWORD(lParam) == CTLCOLOR_EDIT) {
            SelectObject(wParam, Main::hSmallFont);
            return Main::hEditBrush;
        } else
            return Main::hBackBrush;
    case WM_PAINT:

        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        PaintTravelDlg(hDlg);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return 1;
    case WM_DRAWITEM:

        // The CD never reads dis, so the line that saves it is a best guess.
        DrawBtn(hDlg, (LPDRAWITEMSTRUCT)lParam, wParam);
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        return 1;
    case WM_TIMER:

        // Even a stopped journey reaches the palette hook.
        traveling->CycleColors();

        // A moving journey updates its state before drawing the next frame.
        if (traveling->simState == simmoving) {
            traveling->Update(hDlg);
            traveling->Animate(hDlg);
        }
        ++traveling->tics;
        return 1;
    case WM_ACTIVATE:

        if (!wParam)
            traveling->Stop(hDlg);
        return 1;
    case WM_COMMAND:

        // The journal sends edit notifications as well as commands.
        if (wParam == ID_JOURNAL) {
            unsigned int notification = HIWORD(lParam);
            if (notification != EN_SETFOCUS &&
                notification != EN_KILLFOCUS &&
                notification != EN_MAXTEXT &&
                notification != EN_JOURNAL_MODIFIED) break;
        }

        // Button commands and accepted notifications share the same path.
        return ProcessTrvCommand(hDlg, wParam, lParam);
    case OTM_TRAIL_EVENT:

        // Skip the grave marker event when epitaphs are off.
        if (currentevent.eventID == 12 &&
            !Main::enableEpitaphs)
            return 1;

        oldSimState = traveling->simState;
        if (currentevent.eventID > 0) {
            traveling->Suspend(hDlg);
            traveling->eventInProgress = 1;
            traveling->UpdateConditions(hDlg);
            traveling->DisplayOxBoxCondition(hDlg);
            if (traveling->checkOutcome &&
                currentevent.answer > 0) {
                OTMessageBox(hDlg, currentevent.summary, "", 0);
                traveling->checkOutcome = 0;
            } else {
                UINT dlgTemplate;
                if (currentevent.answer == -1) {

                    if (currentevent.guidebookpage > -1)
                        // Template 249 includes a guidebook button.
                        dlgTemplate = 249;
                    else
                        dlgTemplate = 248;
                } else {

                    if (currentevent.guidebookpage > -1)
                        // Use the guidebook version of the choice dialog.
                        dlgTemplate = 247;
                    else
                        dlgTemplate = 246;
                }
                ShowModalDialog(Main::hInstance, hDlg,
                                (DLGPROC)EventDlgProc, dlgTemplate, -1);
                if (currentevent.answer > 0)
                    traveling->checkOutcome = 1;
                else
                    traveling->checkOutcome = 0;
            }
            if (!usergame->GetWagonCondition())
                traveling->eventInProgress = 0;

            if (!atLandmark && oldSimState == simmoving)
                // Continue rechecks the party and wagon after the event.
                traveling->Continue(hDlg);
            else if (atLandmark &&
                     oldSimState == simmoving)
                // Keep the landmark visible while time advances.
                traveling->simState = simmoving;

            // Some events supply only a dialog and leave no journal text.
            if (*currentevent.logsummary)
                traveling->trailLog->AddEntry(currentevent.logsummary);
        }
        return 1;
    case OTM_PAUSE_AUDIO:

        if (midi_playing)
            CloseMidi();
        if (Main::cdROMversion)
            CloseMCI();  // Fall through to pause the simulation.
    case OTM_PAUSE:

        if (traveling->wagonState == rivercrossing)
            // Freeze the animation on its current frame.
            KillTimer(hDlg, traveling->hTimer);
        else
            // Use the normal stopped state on the trail.
            traveling->Stop(hDlg);
        return 1;
    case OTM_RESTART_TIMER:

        if (IsWindowVisible(hDlg)) {
            traveling->SetTunes(hDlg);
            traveling->hTimer = SetTimer(hDlg, 4900, 50, 0);
            traveling->Resume(hDlg);
        }
        break;
    case OTM_SIM_SPEED:

        traveling->ticsPerHalfDay = Main::simSpeed * 500 / 50;
        return 1;
    case OTM_CLOSE_AUDIO:

        CloseMidi();
        if (Main::cdROMversion)
            CloseMCI();
        return 1;
    case OTM_RESUME:

        traveling->Resume(hDlg);
        break;
    case OTM_SHOW_DEATH:

        // The parent window owns the transition to the death screen.
        PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0);
        return 1;
    }
    return 0;
}

// Select the owner-drawn bitmap for a travel button.
//
// A full redraw checks the disabled state first. A selection
// change gives the pressed image priority and uses the current
// enabled state to decide which image to restore on release.
//
// The bitmap methods use the button ID to select the action.
// Windows supplies a device context clipped to the control.
void DrawBtn(HWND hDlg, LPDRAWITEMSTRUCT dis, UINT id)
{

    SelectPalette(dis->hDC, Main::hPal, 0);
    RealizePalette(dis->hDC);
    switch (dis->itemAction) {
    case ODA_DRAWENTIRE:
        if (dis->itemState & ODS_DISABLED)
            traveling->DrawBtnDim(dis->hDC, id);
        else
            traveling->DrawBtnUp(dis->hDC, id);
        break;
    case ODA_SELECT:
        if (dis->itemState & ODS_SELECTED)
            // Show the pressed bitmap while the button is held.
            traveling->DrawBtnDown(dis->hDC, id);
        else if (dis->itemState & ODS_DISABLED)
            traveling->DrawBtnDim(dis->hDC, id);
        else
            // Releasing an enabled button restores its normal image.
            traveling->DrawBtnUp(dis->hDC, id);
        break;
    }
}

// Fit the travel dialog inside the parent client area.
//
// Map the text fields and owner-drawn buttons using the current
// dialog base units before loading the travel graphics.
void InitTravelDlg(HWND hDlg)
{
    int i;
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Keep a ten-pixel border on every side. The placement uses
    // client coordinates, while the controls in the template use
    // dialog units.
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // Only the fields and the buttons need unit conversion.
    for (i = 4200; i <= 4219; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    for (i = ID_CONTINUE; i <= ID_HUNT; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);

    // The travel object owns the controls that the template omits.
    if (!(traveling = new TravelClass)) {
        MessageBox(hDlg, OT_TEXT_TRAVEL_ALLOC, "", MB_OK);
        return;
    }

    traveling->Init(Main::hInstance, hDlg);
}

// Realize the game palette before painting the update region.
// The complete scene uses the device context supplied by
// BeginPaint and restores the journal caret when finished.
void PaintTravelDlg(HWND hDlg)
{
    tagPAINTSTRUCT ps;
    tagRECT rect;
    HDC hDC;

    if (!GetUpdateRect(hDlg, &rect, 0))
        // A paint message can arrive with an empty update region.
        return;

    hDC = BeginPaint(hDlg, &ps);

    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    traveling->Display(hDlg, hDC);

    EndPaint(hDlg, &ps);
}

// Dispatch one travel command.
//
// A modal command can interrupt either a running trip or a stop.
// Resume only when travel was underway and the party is still on
// the trail or waiting for the wagon to recover.
long ProcessTrvCommand(HWND hDlg, unsigned int wParam, long lParam)
{

    // Save the previous state before suspending the simulation.
    SimState oldSimState;

    // River setup and animation handle their own input.
    if (traveling->wagonState == rivercrossing ||
        traveling->wagonState == setuprivercrossing)
        return 0;

    oldSimState = traveling->simState;
    traveling->Suspend(hDlg);
    if (Main::cdROMversion) {
        if (mci_playing)
            CloseMCI();
    } else
        CloseMidi();

    // The button ID identifies the action or current setting.
    switch (wParam) {
    case ID_DROP:
        traveling->DoDrop(hDlg);

        // Dropping supplies can make travel possible again.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_GUIDE:

        traveling->DoGuideBook(hDlg, landmark->GuideBookPage());

        // Reading the guide does not itself change the route.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_STATUS:

        // Allow only one modeless status window. If it already
        // exists, leave the current view intact. A new window
        // stops the clock before showing the party details.
        if (!IsWindow(Main::hNonModalChild2)) {
            traveling->Stop(hDlg);
            traveling->DoStatus(hDlg);
        }
        break;
    case ID_FILLING:
    case ID_MEAGER:
    case ID_BARE_BONES:

        traveling->DoRations(hDlg);

        // The dialog can return without changing the ration level.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_STORE:

        if (!atLandmark || !landmark->GetStoreBmpID()) {

            OTMessageBox(hDlg, OT_TEXT_NO_STORE, "Store", 0);
        } else {
            PostMessage(GetParent(hDlg), OTM_SHOW_STORE, 0, 0);
        }
        break;
    case ID_TRADE:

        traveling->DoTrade(hDlg);

        // The exchange may have supplied a needed part.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_TALK:

        traveling->DoTalk(hDlg);

        // Return to the same scene after the conversation.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);

        break;
    case ID_REST:

        traveling->DoRest(hDlg);

        // An accepted rest can start its own whole-day clock.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_STEADY:
    case ID_STRENUOUS:
    case ID_GRUELING:

        traveling->DoPace(hDlg);

        // Recompute the travel intervals after a pace change.
        if (oldSimState == simmoving)
            if (!atLandmark ||
                (atLandmark && usergame->GetWagonCondition()))
                traveling->Continue(hDlg);
        break;
    case ID_HUNT:

        int cantHunt = 1;
        signed char header[10];
        signed char text[80];

        memset(text, 0, sizeof(text));
        LoadString(Main::hInstance, 0x3d4, header, 9);
        if (atLandmark) {
            LoadString(Main::hInstance, 0x3d5, text, 79);
            OTMessageBox(hDlg, text, header, 0);

        } else if (video_256 && traveling->timeOfDay >= sunset) {
            LoadString(Main::hInstance, 0x3d6, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else if (usergame->GetWeather() == veryrainy ||
                   usergame->GetWeather() == thunderstorm) {
            LoadString(Main::hInstance, 0x3d7, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else if (usergame->GetWeather() == verysnowy ||
                   usergame->GetWeather() == blizzard) {
            LoadString(Main::hInstance, 0x3d8, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else if (usergame->GetWeather() == hail) {
            LoadString(Main::hInstance, 0x3d9, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else if (usergame->GetWeather() == duststorm) {
            LoadString(Main::hInstance, 0x3da, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else if (usergame->GetWeather() == fog) {
            LoadString(Main::hInstance, 0x3db, text, 79);
            OTMessageBox(hDlg, text, header, 0);
        } else {
            cantHunt = 0;
        }
        if (cantHunt) {
            if (oldSimState == simmoving)
                traveling->Continue(hDlg);
        } else {
            PostMessage(GetParent(hDlg), OTM_START_HUNT, 0, 0);
            traveling->Stop(hDlg);

            usergame->DowngradeWagonCondition(delayed, 1);
            usergame->ANewDay(traveling->travelTics * 100 / traveling->travelTicsPerDay);
            traveling->tics = traveling->travelTics = 1;
        }
        break;
    case ID_CONTINUE:

        Main::newGameData = 1;
        traveling->Continue(hDlg);
        break;
    case ID_TIMEOUT:

        traveling->Stop(hDlg);
        break;
    case ID_JOURNAL:

        switch (HIWORD(lParam)) {
        case EN_SETFOCUS:
            traveling->Stop(hDlg);

            PostMessage(GetParent(hDlg), OTM_JOURNAL_SETFOCUS,
                        LOWORD(lParam), 0);
            break;
        case EN_KILLFOCUS:
            PostMessage(GetParent(hDlg), OTM_JOURNAL_KILLFOCUS, 0, 0);
            break;
        case EN_MAXTEXT:
            traveling->trailLog->HandleOverflow();
            break;
        case EN_JOURNAL_MODIFIED:
            traveling->trailLog->ResetCaret();
            break;
        }
        break;
    }
    return 0;

}
