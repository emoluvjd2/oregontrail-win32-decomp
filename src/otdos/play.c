/* The travel screen owns a map, an animated wagon, a journal and
   one optional panel. The other overlays operate on this shared state. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "sound.h"
#include "anim.h"
#include "hunt.h"
#include "otalloc.h"

static int panelType;
static struct Dialog *panel;
static void *music;
static int musicActive;
int journalDay;
int tradeSelection;

#include "game.h"
#include "options.h"

enum {
    NO_PANEL, PACE_PANEL, RATIONS_PANEL, REST_PANEL, TALK_PANEL,
    STATUS_PANEL, TRAVELING, TRADE_PANEL, WARNING_PANEL, RIVER_PANEL,
    GUIDE_PANEL, EXIT_PANEL
};
enum { TIPPED, STUCK, SANK, SUPPLIES_WET, SAFE };
enum { WAGON_TIPPED = 10, WAGON_SANK = 11 };
enum { GRASS = 168, SKY = 228, ALERT_COLOR = 3, PAUSE_COLOR = 1 };
enum { END_OF_TRAIL = 17, JOURNAL_LIST = 99 };
enum { BACK_TO_MENU = -1, KEEP_PLAYING, LEAVE_GAME, ARRIVED, DIED, RAFTING };

int CloseRiver(struct Dialog *panel);
int CloseWarning(struct Dialog *panel);
int ClosePace(struct Dialog *panel);
int CloseRations(struct Dialog *panel);
int CloseRest(struct Dialog *panel);
int CloseTrade(struct Dialog *panel);
int CloseStatus(void);
int CloseGuide(struct Dialog *panel);
int CloseExitDialog(struct Dialog *panel);
int ShowLosses(struct Dialog **panel, int sank, struct Game *game, struct Game *lost);
int ShowWarning(struct Dialog **panel, int kind, struct Game *game, char *town);
int CrossingLosses(struct Game *game, struct Game *lost, int depth, int method);
int ListSupplies(char *text, struct Event *event);

/* Each panel owns its controls. The status screen owns a font instead. */
int ClosePanel(void)
{
    int result = 1;

    switch (panelType) {
    case NO_PANEL:
        break;
    case RIVER_PANEL:
        result = CloseRiver(panel);
        break;
    case WARNING_PANEL:
        result = CloseWarning(panel);
        break;
    case PACE_PANEL:
        result = ClosePace(panel);
        break;
    case RATIONS_PANEL:
        result = CloseRations(panel);
        break;
    case REST_PANEL:
        result = CloseRest(panel);
        break;
    case TRADE_PANEL:
        result = CloseTrade(panel);
        break;
    case STATUS_PANEL:
        result = CloseStatus();
        break;
    case GUIDE_PANEL:
        result = CloseGuide(panel);
        break;
    case EXIT_PANEL:
        result = CloseExitDialog(panel);
        break;
    default:
        break;
    }
    return result;
}

enum { MAP_LEFT = 116, MAP_RIGHT = 377, APPROACH_MILES = 63 };
enum { LANDMARK_WIDTH = 118, LANDMARK_HEIGHT = 30, SCROLL_WIDTH = 525 };
enum { FIRST_STOP, FORT_KEARNEY = 3, FORT_BRIDGER = 8, FORT_BOISE = 13,
       FORT_WALLA_WALLA = 15 };
enum { NEW_GAME = 2, OPEN_GAME = 1 };
enum {
    MAP_BUTTON = 10, GUIDE_BUTTON, STATUS_BUTTON, RATIONS_BUTTON, STORE_BUTTON,
    TRADE_BUTTON, TALK_BUTTON, REST_BUTTON, PACE_BUTTON, HUNT_BUTTON,
    GO_BUTTON, OPTIONS_BUTTON
};
enum { ON_TRAIL, RELOAD_TRAIL, AFTER_HUNT, AFTER_PURCHASE };
enum { WAGON_FULL, CARRY_LIMIT, BROUGHT_ALL };
enum { TAKE_TRAIL = 1, RAFT = 3, CROSS_RIVER, NEED_CLOTHES, NEED_TOLL, NEED_FARE };
enum {
    NO_STORE, BAD_WEATHER, NEAR_TOWN, OUT_OF_OXEN, BROKEN_WAGON,
    OX_SICK, CROSSED, NO_BULLETS, WAGON_STUCK, WAGON_WET,
    NO_CLOTHES = 12, NO_TOLL, NO_FARE
};
enum { LOST_PASSENGER = 1, LOST_LEADER = 2 };
enum { SAVE_AND_EXIT = 1, CANCEL_EXIT = 3 };

int ChooseParty(struct Game *game);
char *ChooseOpenPath(char *extension);
int LoadGame(struct Game *game, char *path);
int Store(int starting, struct Game *game);
int Temperature(struct Game *game);
void ShowJournal(struct Dialog *panel, int number);
int HuntingOutcome(struct Dialog **panel, int bullets, int shot,
                   int carried, int result);
int ShowLandmark(int landmark);
int DrawMap(struct Game *game, struct Animation **wagon,
            struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
            struct GXImage *landmarks, int *row, int *landmarkX);
void DrawLandscape(struct Game *game, struct Animation **wagon,
                   struct GXImage *hills, int hillX, struct GXImage *trail, int trailX,
                   struct GXImage *landmarks, int *row, int *landmarkX);
int DrawRoute(long distance, int route);
int OpenGuide(struct Dialog **panel, int landmark);
int ShowStatus(struct Game *game);
int OpenRations(struct Dialog **panel);
int OpenTrade(struct Dialog **panel);
int Talk(int landmark);
int OpenRest(struct Dialog **panel);
int OpenPace(struct Dialog **panel);
int OpenRiver(struct Dialog **panel, struct Game *game, int *depth);
int ShowBurial(void);
int OpenExitDialog(struct Dialog **panel);
int RiverChoice(struct Input *input, struct Dialog **panel,
                struct Game *game, int *method, void *journal);
int CrossRiver(struct Game *game, int method, int depth);
int CheckWarning(struct Input *input, struct Dialog *panel);
int ChoosePace(struct Input *input, struct Dialog **panel,
               struct Game *game, void *journal);
int ChooseRations(struct Input *input, struct Dialog **panel,
                  struct Game *game, void *journal);
int ChooseRest(struct Input *input, struct Dialog **panel, struct Game *game);
int ChooseTrade(struct Input *input, struct Dialog **panel,
                void *journal, struct Game *game);
int GuideChoice(struct Input *input, struct Dialog **panel);
int ExitChoice(struct Input *input, struct Dialog *dialog);

int PlayGame(struct Game *game);
int LoadScenery(struct GXImage **wagonImage, struct GXImage **hills,
                struct GXImage **grass, struct GXImage **landmarks,
                struct GXImage **weather, int *count, struct Animation **wagon);
int LandmarkMileage(int route, int landmark);
int DrawDay(struct Game *game);
int PlayLandmarkMusic(int landmark);
int DrawReadings(struct Game *game);
int CloseTrail(struct Dialog *controls, struct GXImage *grass, struct GXImage *landmarks,
               struct GXImage *hills, struct GXImage *wagonImage, struct GXImage *weather,
               struct Animation **wagon, int count, struct Dialog *journal);
int FreeScenery(struct GXImage *grass, struct GXImage *landmarks,
                struct GXImage *hills, struct GXImage *wagonImage,
                struct GXImage *weather, struct Animation **wagon, int count);
int ReportCrossing(int method, void *journal, struct Game *game, int depth,
                   int result, struct Dialog **message);
int FormatDate(struct Game *game, char *text);

/* A distance equal to the next landmark's mileage means we have
   arrived. The journey advances to the next stop on departure. */
#define AT_STOP(n) (LandmarkMileage(game->route, (n)) == game->distance)
#define AT_LANDMARK AT_STOP(game->landmark)

#define RESET_PALETTE() \
    if (screenDepth == 8) { \
        palette256[GRASS][0] = 17; \
        palette256[GRASS][1] = 63; \
        palette256[GRASS][2] = 1; \
        palette256[SKY][0] = 25; \
        palette256[SKY][1] = 54; \
        palette256[SKY][2] = 63; \
        gxSetDisplayPalette(palette256); \
    }

int PlayGame(struct Game *game)
{
    int loaded = 0;
    /* Only retail opens a saved file. The common declaration affects
       Borland's optimization even when no path is needed in the demo. */
    char *path;
    struct Input event;
    struct Dialog *controls, *journal;
    struct Input *input;
    struct GXImage *grass, *landmarks, *hills, *wagonImage, *weather;
    int bullets, choice, go = 1, drowned = 0, exitRequest;
    int huntResult, i, shot, landmarkX, showingPicture, redraw;
    int hillX, grassX, survivors, reload, crossing, done;
    int journalVisible, pending, stopped, carried, count, handled;
    long lastGrass, lastHills, lastDay, lastWater, lastSky, lastLandmark;
    struct Animation *wagon[1];
    int miles, lastDistance, newDay;
    char text[170], number[170];
    int row[] = { 0, 12, 12, 0, 1, 2, 3, 4, 5, 12, 6, 7, 12, 8, 9, 10, 11, 13 };
    int firstDay = 1, depth, method;
    int style = 0, logged = 0, lastStop = 0;
    struct Game *before;
    struct Event supplies;
    char *towns[] = { OT_TRAIL_TOWNS };

    done = KEEP_PLAYING;
    musicActive = 0;
    journalDay = 0;
    grSetMouseStyle(grCTIME, colors[WHITE]);
    controls = LoadDialog("WELCOME.CTR");
    grSetMouseStyle(grCARROW, colors[WHITE]);
    choice = RunDialog(controls);
    CloseDialog(controls);
    switch (choice) {
    case NEW_GAME:
        i = ChooseParty(game);
        break;
    case OPEN_GAME:
#ifdef DEMO
        grSetMouseStyle(grCTIME, colors[WHITE]);
        controls = LoadDialog("NOTIMP.CTR");
        grSetMouseStyle(grCARROW, colors[WHITE]);
        choice = RunDialog(controls);
        CloseDialog(controls);
        /* The demo assigns EXIT_GAME here and again at the shared
           cancellation below. Both stores appear in the executable. */
        i = EXIT_GAME;
#else
        path = ChooseOpenPath("GAM");
        if (path) {
            if (!LoadGame(game, path)) {
                i = 0;
                loaded = 1;
            } else
                i = EXIT_GAME;
            FreeMemory(path);
        } else
#endif
            i = EXIT_GAME;
        break;
    default:
        i = choice;
    }
    if (i == EXIT_GAME)
        done = BACK_TO_MENU;
    if (i == QUIT_TO_DOS)
        done = LEAVE_GAME;

    /* A saved party already owns its supplies and has a departure date. */
    if (!done && !loaded) {
        i = Store(1, game);
        if (i == EXIT_GAME)
            done = BACK_TO_MENU;
        if (i == QUIT_TO_DOS)
            done = LEAVE_GAME;
        if (!done) {
            grSetMouseStyle(grCTIME, colors[WHITE]);
            controls = LoadDialog("MONTH.CTR");
            grSetMouseStyle(grCARROW, colors[WHITE]);
            i = RunDialog(controls);
            CloseDialog(controls);
            if (i == EXIT_GAME)
                done = BACK_TO_MENU;
            if (i == QUIT_TO_DOS)
                done = LEAVE_GAME;
            if (!done) {
                game->month = i;
                game->healthPenalty = 0;
                game->health = 0;
                game->hardship = 0;
                game->sickOx = 0;
                game->pace = 0;
                game->rations = 0;
                game->year = 1848;
                game->day = 1;
                game->distance = 0;
                game->landmark = FIRST_STOP;
                game->stopped = 1;
                game->weather = SUNNY;
                game->temperature = 0;
                game->snow = 0;
                game->rain = 0;
                game->rest = 0;
                game->delay = 0;
                game->brokenPart = 0;
                game->route = BOTH_FORTS;
                game->lastHunt = -50;
                for (i = 0; i < PARTY_SIZE; i++) {
                    game->recovery[i] = 0;
                    if (strlen(game->name[i]))
                        game->condition[i] = HEALTHY;
                    else
                        game->condition[i] = DEAD;
                }
                game->temperature = Temperature(game);
                if (game->month == 2)
                    game->snow = gxGetRandom(1200);
                game->rain = (7 - game->month) * 100L + gxGetRandom(100);
            }
        }
    }
    /* The day clock, weather, scenery and wagon move independently. */
    grSetMouseStyle(grCTIME, colors[WHITE]);
    gxBeginTimer(gxLOWRES);
    lastDay = gxGetTime();
    lastWater = gxGetTime();
    lastSky = gxGetTime();
    lastHills = gxGetTime();
    lastGrass = gxGetTime();
    lastLandmark = gxGetTime();
    hillX = SCROLL_WIDTH;
    grassX = SCROLL_WIDTH;
    landmarkX = 0;
    tradeSelection = 0;

    /* Shopping, hunting and options temporarily release the travel art.
       The outer loop restores it and the inner loop runs the journey. */
    while (!done) {
        grSetMouseStyle(grCTIME, colors[WHITE]);
        RESET_PALETTE();
        grDisplayMouse(grHIDE);
        ShowImage("TRAIL.PCC", 31, 31);
        grDisplayMouse(grSHOW);
        controls = LoadDialog("TRAIL.CTR");
        journal = LoadDialog("TRAILLOG.CTR");
        ShowJournal(journal, JOURNAL_LIST);
        SetButton(RATIONS_BUTTON, game->rations, controls);
        SetButton(PACE_BUTTON, game->pace, controls);
        ShowDialog(controls);
        ShowDialog(journal);
        grSetEventMask(PRESS_EVENTS);
        grClearEvents();
        LoadScenery(&wagonImage, &hills, &grass, &landmarks, &weather, &count, wagon);
        if (loaded) {
            if (LandmarkMileage(game->route, game->landmark) - APPROACH_MILES <
                game->distance) {
                landmarkX = wagon[0]->x - 120;
                landmarkX -= LandmarkMileage(game->route, game->landmark) - game->distance;
            }
            logged = AT_LANDMARK;
            /* The game saves this value but never reads it again. */
            lastStop = game->landmark;
            firstDay = 0;
            loaded = 0;
        }
        DrawDay(game);
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(weather, game->weather * 38, 0, 400, 100, 438, 147, gxSET);
        grSetMouseStyle(grCARROW, colors[WHITE]);
        grDisplayMouse(grSHOW);
        if (firstDay) {
            supplies.food = game->food;
            supplies.wheels = game->wheels;
            supplies.axles = game->axles;
            supplies.tongues = game->tongues;
            supplies.bullets = game->bullets;
            supplies.clothing = game->clothing;
            supplies.oxen = game->oxen;
            supplies.money = game->money;
            strcpy(text, OT_TRAIL_START);
            ListSupplies(text, &supplies);
            strcat(text, ".");
            AddJournal(game, journal, text, style);
            firstDay = 0;
        }
        miles = 1;
        lastDistance = 0;
        /* On the first visit the original tests reload before setting
           it. Later visits use the reason the previous screen closed. */
        if (reload == AFTER_HUNT) {
            panelType = WARNING_PANEL;
            HuntingOutcome(&panel, bullets, shot, carried, huntResult);
            if (carried) {
                strcpy(text, OT_TRAIL_BROUGHT);
                itoa(carried, number, 10);
                strcat(text, number);
                strcat(text, OT_TRAIL_POUND);
                if (carried > 1)
                    strcat(text, "s");
                strcat(text, OT_TRAIL_FOOD);
                AddJournal(game, journal, text, style);
            }
        } else {
            if (reload == AFTER_PURCHASE)
                AddJournal(game, journal, text, style);
            if (AT_LANDMARK) {
                ShowLandmark(game->landmark);
                PlayLandmarkMusic(game->landmark);
                showingPicture = 1;
            } else {
                DrawMap(game, wagon, hills, hillX, grass, grassX,
                        landmarks, row, &landmarkX);
                showingPicture = 0;
            }
            panelType = NO_PANEL;
        }
        reload = ON_TRAIL;
        journalVisible = 1;
        redraw = 0;
        stopped = 1;
        do {
            pending = 2;
            input = &event;
            if (redraw) {
                if (!stopped) {
                    panelType = TRAVELING;
                    game->stopped = 0;
                    go = 0;
                    SetButton(GO_BUTTON, 2, controls);
                    ShowDialog(controls);
                } else
                    panelType = NO_PANEL;
                showingPicture = 0;
                redraw = 0;
                DrawReadings(game);
                DrawMap(game, wagon, hills, hillX, grass, grassX,
                        landmarks, row, &landmarkX);
            }

            /* The grass scrolls faster than the distant hills. The wagon
               uses its own animation interval, shortened at higher paces. */
            if (!game->stopped && !game->delay && !game->rest) {
                if (gxElapsedTime(lastHills) > 525 - game->pace * 75) {
                    lastHills = gxGetTime();
                    gxVirtualDisplay(hills, hillX, 0, MAP_LEFT, 61, MAP_RIGHT, 74, gxSET);
                    hillX--;
                    if (hillX < 0)
                        hillX = SCROLL_WIDTH;
                }
                if (gxElapsedTime(lastGrass) > 175 - game->pace * 50) {
                    lastGrass = gxGetTime();
                    gxVirtualDisplay(grass, grassX, 0, MAP_LEFT, 105, MAP_RIGHT, 110, gxSET);
                    grassX -= 5;
                    if (grassX < 0)
                        grassX = SCROLL_WIDTH;
                }
                if (wagon[0]->interval - game->pace * 50 < gxElapsedTime(wagon[0]->lastDraw)) {
                    wagon[0]->lastDraw = gxGetTime();
                    wagon[0]->active = 1;
                    DrawFrame(wagon[0]);
                }
            }
            if (lastDistance < game->distance)
                miles = game->distance - lastDistance;
            lastDistance = game->distance;
            if (screenDepth == 8 && AT_LANDMARK && showingPicture) {
                CyclePalette(&lastWater, 120, 113, 121, 0);
                CyclePalette(&lastSky, 75, 212, 220, 0);
            }
            if (CheckMidiIn() && musicActive && SequenceStatus() == SEQ_DONE) {
                FreeMemory(music);
                musicActive = 0;
            }

            /* Offer the input to the journal first. A choice in the
               toolbar closes the old panel before opening another. */
            if (!grGetEvent(input)) {
                pending--;
                handled = 0;
                choice = 0;
                if (journalVisible) {
                    if ((choice = DialogChoice(input, journal)) >= 0) {
                        if (choice != EXIT_GAME && choice != QUIT_TO_DOS)
                            choice = 0;
                        handled = 1;
                    }
                }
                if (!handled)
                    choice = DialogChoice(input, controls);
                if (choice > 0) {
                    if (CheckMidiIn()) {
                        MidiStop();
                        if (musicActive) {
                            FreeMemory(music);
                            musicActive = 0;
                        }
                    }
                    pending--;
                    ClosePanel();
                    if (drowned == LOST_LEADER) {
                        done = DIED;
                        CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                   weather, wagon, count, journal);
                        choice = 0;
                    }
                    stopped = game->stopped;
                    if (!journalVisible) {
                        ShowDialog(journal);
                        journalVisible = 1;
                    }
                    if (panelType == TRAVELING) {
                        SetButton(GO_BUTTON, 1, controls);
                        ShowDialog(controls);
                        panelType = NO_PANEL;
                        game->stopped = 1;
                        DrawReadings(game);
                        if (choice != GO_BUTTON)
                            go = 1;
                    }
                    switch (choice) {
                    case MAP_BUTTON:
                        if (!AT_LANDMARK) {
                            if (panelType || showingPicture == 1) {
                                DrawMap(game, wagon, hills, hillX, grass, grassX,
                                        landmarks, row, &landmarkX);
                                showingPicture = 0;
                                panelType = NO_PANEL;
                            }
                        } else {
                            if (panelType)
                                showingPicture = 0;
                            if (!showingPicture) {
                                ShowLandmark(game->landmark);
                                PlayLandmarkMusic(game->landmark);
                                showingPicture = 1;
                            } else {
                                DrawMap(game, wagon, hills, hillX, grass, grassX,
                                        landmarks, row, &landmarkX);
                                showingPicture = 0;
                            }
                            panelType = NO_PANEL;
                        }
                        break;
                    case GUIDE_BUTTON:
                        panelType = GUIDE_PANEL;
                        if (AT_LANDMARK)
                            OpenGuide(&panel, game->landmark);
                        else
                            OpenGuide(&panel, game->landmark - 1);
                        break;
                    case STATUS_BUTTON:
                        panelType = STATUS_PANEL;
                        ShowStatus(game);
                        break;
                    case RATIONS_BUTTON:
                        panelType = RATIONS_PANEL;
                        OpenRations(&panel);
                        break;
                    case STORE_BUTTON:
                        /* Only the starting town and the forts have stores.
                           Record the difference in supplies on returning. */
                        if (AT_STOP(FIRST_STOP) || AT_STOP(FORT_KEARNEY) ||
                            AT_STOP(FORT_LARAMIE) || AT_STOP(FORT_BRIDGER) ||
                            AT_STOP(FORT_HALL) || AT_STOP(FORT_BOISE) ||
                            AT_STOP(FORT_WALLA_WALLA)) {
                            RESET_PALETTE();
                            CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                       weather, wagon, count, journal);
                            before = AllocateMemory(sizeof(*before));
                            before->tongues = game->tongues;
                            before->wheels = game->wheels;
                            before->axles = game->axles;
                            before->bullets = game->bullets;
                            before->clothing = game->clothing;
                            before->food = game->food;
                            before->oxen = game->oxen;
                            if (Store(0, game)) {
                                supplies.food = game->food - before->food;
                                supplies.wheels = game->wheels - before->wheels;
                                supplies.axles = game->axles - before->axles;
                                supplies.tongues = game->tongues - before->tongues;
                                supplies.bullets = game->bullets - before->bullets;
                                supplies.clothing = game->clothing - before->clothing;
                                supplies.oxen = game->oxen - before->oxen;
                                supplies.money = 0;
                                strcpy(text, OT_TRAIL_BOUGHT);
                                number[0] = 0;
                                ListSupplies(number, &supplies);
                                if (strlen(number)) {
                                    strcat(text, number);
                                    strcat(text, OT_TRAIL_STORE);
                                    reload = AFTER_PURCHASE;
                                } else
                                    reload = RELOAD_TRAIL;
                            } else
                                reload = RELOAD_TRAIL;
                            FreeMemory(before);
                        } else {
                            panelType = WARNING_PANEL;
                            ShowWarning(&panel, NO_STORE, game, towns[game->landmark]);
                        }
                        break;
                    case TRADE_BUTTON:
                        panelType = TRADE_PANEL;
                        OpenTrade(&panel);
                        break;
                    case TALK_BUTTON:
                        panelType = TALK_PANEL;
                        Talk(game->landmark);
                        break;
                    case REST_BUTTON:
                        panelType = REST_PANEL;
                        OpenRest(&panel);
                        break;
                    case PACE_BUTTON:
                        panelType = PACE_PANEL;
                        OpenPace(&panel);
                        break;
                    case HUNT_BUTTON:
                        if (!AT_LANDMARK && game->bullets && game->weather < STORM) {
                            grSetMouseStyle(grCTIME, colors[WHITE]);
                            AddJournal(game, journal, OT_TRAIL_HUNT, style);
                            CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                       weather, wagon, count, journal);
                            bullets = game->bullets;
                            shot = Hunt(&game->bullets, game->month, game->weather,
                                        game->snow > 0, game->lastHunt, game->distance,
                                        game->landmark - 1, settings.huntingSeconds);
                            game->lastHunt = game->distance;

                            /* One person can bring back 100 pounds. Two or
                               more can bring 200, if the wagon has room. */
                            huntResult = BROUGHT_ALL;
                            survivors = PARTY_SIZE;
                            for (i = 0; i < PARTY_SIZE; i++)
                                survivors -= game->condition[i] == DEAD;
                            if ((shot > 100 && survivors < 2) || shot > 200) {
                                carried = 100 + (survivors > 1) * 100;
                                huntResult = CARRY_LIMIT;
                            }
                            if (shot + game->food > MAX_FOOD) {
                                if (huntResult == CARRY_LIMIT) {
                                    if (MAX_FOOD - game->food < carried) {
                                        carried = MAX_FOOD - game->food;
                                        huntResult = WAGON_FULL;
                                    }
                                } else {
                                    carried = MAX_FOOD - game->food;
                                    huntResult = WAGON_FULL;
                                }
                            }
                            if (huntResult == BROUGHT_ALL)
                                carried = shot;
                            game->food += carried;
                            bullets -= game->bullets;
                            reload = AFTER_HUNT;
                        } else {
                            panelType = WARNING_PANEL;
                            if (game->weather >= STORM)
                                ShowWarning(&panel, BAD_WEATHER, game, towns[game->landmark]);
                            else if (!game->bullets)
                                ShowWarning(&panel, NO_BULLETS, game, towns[game->landmark]);
                            else
                                ShowWarning(&panel, NEAR_TOWN, game, towns[game->landmark]);
                        }
                        break;
                    case GO_BUTTON:
                        if (AT_LANDMARK && !game->rest) {
                            if ((i = OpenRiver(&panel, game, &depth)) != 0) {
                                if (i == CROSS_RIVER)
                                    journalVisible = 0;
                                panelType = RIVER_PANEL;
                            }
                        }
                        if (drowned) {
                            if (drowned == LOST_LEADER) {
                                done = DIED;
                                CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                           weather, wagon, count, journal);
                            } else {
                                panelType = NO_PANEL;
                                ShowBurial();
                                PlayLandmarkMusic(END_OF_TRAIL);
                                showingPicture = 1;
                                game->stopped = 1;
                            }
                            drowned = 0;
                        } else if (panelType != RIVER_PANEL && go) {
                            /* A spare acquired while stopped can repair
                               the wagon before it sets out again. */
                            if (game->brokenPart) {
                                switch (game->brokenPart - 1) {
                                case WHEEL:
                                    if (game->wheels) {
                                        game->brokenPart = 0;
                                        game->wheels--;
                                    }
                                    break;
                                case AXLE:
                                    if (game->axles) {
                                        game->brokenPart = 0;
                                        game->axles--;
                                    }
                                    break;
                                case TONGUE:
                                    if (game->tongues) {
                                        game->brokenPart = 0;
                                        game->tongues--;
                                    }
                                    break;
                                }
                            }
                            if (!game->brokenPart && game->oxen) {
                                if (game->oxen == 1 && game->sickOx) {
                                    panelType = WARNING_PANEL;
                                    ShowWarning(&panel, OX_SICK, game, towns[game->landmark]);
                                } else {
                                    panelType = TRAVELING;
                                    game->stopped = 0;
                                    go = 0;
                                    SetButton(GO_BUTTON, 2, controls);
                                    ShowDialog(controls);
                                    if (AT_LANDMARK && !game->rest) {
                                        logged = 0;
                                        game->landmark++;
                                        game->distance++;
                                        landmarkX = 0;
                                    }
                                    DrawReadings(game);
                                    DrawMap(game, wagon, hills, hillX, grass, grassX,
                                            landmarks, row, &landmarkX);
                                    showingPicture = 0;
                                }
                            } else {
                                panelType = WARNING_PANEL;
                                if (!game->oxen)
                                    ShowWarning(&panel, OUT_OF_OXEN, game, towns[game->landmark]);
                                else if (game->brokenPart)
                                    ShowWarning(&panel, BROKEN_WAGON, game, towns[game->landmark]);
                            }
                        } else
                            go = 1;
#ifdef DEMO
                        /* The demonstration ends as the wagon departs
                           Fort Kearney, after the landmark advances. */
                        if (game->landmark > FORT_KEARNEY)
                            done = BACK_TO_MENU;
#endif
                        break;
                    case OPTIONS_BUTTON:
                        RESET_PALETTE();
                        CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                   weather, wagon, count, journal);
                        i = Options(0, game);
                        reload = RELOAD_TRAIL;
                        if (i == BACK_TO_MENU)
                            done = BACK_TO_MENU;
                        else if (i == LEAVE_GAME)
                            done = LEAVE_GAME;
                        break;
                    case EXIT_GAME:
                    case QUIT_TO_DOS:
                        grDisplayMouse(grHIDE);
                        grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
                        grDrawRect(MAP_LEFT, 33, MAP_RIGHT, 232, grFILL);
                        DrawLandscape(game, wagon, hills, hillX, grass, grassX,
                                      landmarks, row, &landmarkX);
                        grDisplayMouse(grSHOW);
                        showingPicture = 0;
                        panelType = EXIT_PANEL;
                        OpenExitDialog(&panel);
                        exitRequest = choice;
                        break;
                    }
                } else if (!choice)
                    pending--;
            }

            /* A panel sees input missed by the toolbar and receives a
               null input on idle ticks, when it can update its display. */
            if (pending && !done) {
                if (pending == 2)
                    input = NULL;
                switch (panelType) {
                case NO_PANEL:
                    break;
                case RIVER_PANEL:
                    if ((i = RiverChoice(input, &panel, game, &method, journal)) > 0) {
                        ClosePanel();
                        if (i != TAKE_TRAIL && i != RAFT && i != NEED_TOLL) {
                            ShowDialog(journal);
                            journalVisible = 1;
                        }
                        switch (i) {
                        case NEED_FARE:
                            panelType = WARNING_PANEL;
                            ShowWarning(&panel, NO_FARE, game, towns[game->landmark]);
                            break;
                        case NEED_CLOTHES:
                            panelType = WARNING_PANEL;
                            ShowWarning(&panel, NO_CLOTHES, game, towns[game->landmark]);
                            break;
                        case NEED_TOLL:
                            panelType = WARNING_PANEL;
                            ShowWarning(&panel, NO_TOLL, game, towns[game->landmark]);
                            break;
                        case RAFT:
                            CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                       weather, wagon, count, journal);
                            done = RAFTING;
                            break;
                        case TAKE_TRAIL:
                            logged = 0;
                            game->landmark++;
                            DrawReadings(game);
                            landmarkX = 0;
                            stopped = 0;
                            redraw = 1;
                            break;
                        case CROSS_RIVER:
                            logged = 0;
                            switch (method) {
                            case FORD:
                                AddJournal(game, journal, OT_TRAIL_FORD, style);
                                break;
                            case CAULK:
                                AddJournal(game, journal, OT_TRAIL_CAULK, style);
                                break;
                            case FERRY:
                                AddJournal(game, journal, OT_TRAIL_FERRY, style);
                                break;
                            case HIRE_GUIDE:
                                AddJournal(game, journal, OT_TRAIL_GUIDE, style);
                                break;
                            }
                            FreeScenery(grass, landmarks, hills, wagonImage,
                                         weather, wagon, count);
                            CloseDialog(controls);
                            CloseDialog(journal);
                            crossing = CrossRiver(game, method, depth);
                            controls = LoadDialog("TRAIL.CTR");
                            journal = LoadDialog("TRAILLOG.CTR");
                            ShowJournal(journal, JOURNAL_LIST);
                            SetButton(RATIONS_BUTTON, game->rations, controls);
                            SetButton(PACE_BUTTON, game->pace, controls);
                            LoadScenery(&wagonImage, &hills, &grass, &landmarks,
                                        &weather, &count, wagon);
                            panelType = WARNING_PANEL;
                            switch (crossing) {
                            case TIPPED:
                            case SANK:
                                drowned = ReportCrossing(method, journal, game,
                                                         depth, crossing, &panel);
                                break;
                            case STUCK:
                                ShowWarning(&panel, WAGON_STUCK, game, towns[game->landmark]);
                                break;
                            case SUPPLIES_WET:
                                ShowWarning(&panel, WAGON_WET, game, towns[game->landmark]);
                                break;
                            default:
                                ShowWarning(&panel, CROSSED, game, towns[game->landmark]);
                            }
                            game->landmark++;
                            DrawReadings(game);
                            landmarkX = 0;
                            stopped = 0;
                            break;
                        }
                    }
                    break;
                case WARNING_PANEL:
                    /* Finish showing the losses before leaving the trail
                       or stopping for a burial. */
                    if (CheckWarning(input, panel)) {
                        ClosePanel();
                        if (drowned) {
                            if (drowned == LOST_LEADER) {
                                done = DIED;
                                CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                           weather, wagon, count, journal);
                            } else {
                                panelType = NO_PANEL;
                                ShowBurial();
                                PlayLandmarkMusic(END_OF_TRAIL);
                                showingPicture = 1;
                                game->stopped = 1;
                            }
                            drowned = 0;
                        } else {
                            redraw = 1;
                            if (AT_LANDMARK) {
                                panelType = NO_PANEL;
                                ShowLandmark(game->landmark);
                                PlayLandmarkMusic(game->landmark);
                                showingPicture = 1;
                                redraw = 0;
                            }
                        }
                    }
                    break;
                case PACE_PANEL:
                    if (ChoosePace(input, &panel, game, journal)) {
                        SetButton(PACE_BUTTON, game->pace, controls);
                        ShowDialog(controls);
                        ClosePanel();
                        redraw = 1;
                        if (AT_LANDMARK) {
                            panelType = NO_PANEL;
                            ShowLandmark(game->landmark);
                            PlayLandmarkMusic(game->landmark);
                            showingPicture = 1;
                            DrawReadings(game);
                            redraw = 0;
                        }
                    }
                    break;
                case RATIONS_PANEL:
                    if (ChooseRations(input, &panel, game, journal)) {
                        SetButton(RATIONS_BUTTON, game->rations, controls);
                        ShowDialog(controls);
                        ClosePanel();
                        redraw = 1;
                        if (AT_LANDMARK) {
                            panelType = NO_PANEL;
                            ShowLandmark(game->landmark);
                            PlayLandmarkMusic(game->landmark);
                            showingPicture = 1;
                            DrawReadings(game);
                            redraw = 0;
                        }
                    }
                    break;
                case REST_PANEL:
                    if (ChooseRest(input, &panel, game)) {
                        ClosePanel();
                        redraw = 1;
                        if (game->rest) {
                            strcpy(text, OT_TRAIL_REST);
                            itoa(game->rest - 1, number, 10);
                            strcat(text, number);
                            strcat(text, OT_TRAIL_DAY);
                            if (game->rest != 2)
                                strcat(text, "s");
                            strcat(text, ".");
                            AddJournal(game, journal, text, style);
                            stopped = 0;
                        } else if (AT_LANDMARK) {
                            panelType = NO_PANEL;
                            ShowLandmark(game->landmark);
                            PlayLandmarkMusic(game->landmark);
                            showingPicture = 1;
                            DrawReadings(game);
                            redraw = 0;
                        }
                    }
                    break;
                case TALK_PANEL:
                    break;
                case TRADE_PANEL:
                    if (ChooseTrade(input, &panel, journal, game)) {
                        ClosePanel();
                        redraw = 1;
                        if (AT_LANDMARK) {
                            panelType = NO_PANEL;
                            ShowLandmark(game->landmark);
                            PlayLandmarkMusic(game->landmark);
                            showingPicture = 1;
                            DrawReadings(game);
                            redraw = 0;
                        }
                    }
                    break;
                case GUIDE_PANEL:
                    GuideChoice(input, &panel);
                    break;
                case STATUS_PANEL:
                    break;
                case TRAVELING:
                    newDay = AdvanceDay(game, &lastDay, journal, &showingPicture, weather);
                    if (newDay && !showingPicture)
                        DrawRoute(game->distance, game->route);
                    if (game->condition[0] == DEAD) {
                        done = DIED;
                        CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                   weather, wagon, count, journal);
                    } else if (AT_STOP(END_OF_TRAIL)) {
                        done = ARRIVED;
                        CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                   weather, wagon, count, journal);
                    }
                    if (!done) {
                        if ((game->brokenPart || !game->oxen ||
                             (game->oxen == 1 && game->sickOx)) && !game->rest)
                            game->stopped = 1;

                        /* Scroll the next landmark into the scene once
                           the party is close enough to see it. */
                        if (!game->stopped && !game->delay && !game->rest &&
                            LandmarkMileage(game->route, game->landmark) -
                            APPROACH_MILES < game->distance) {
                            if (miles < 1)
                                miles = 1;
                            if (1000L * (2L << (2 - settings.travelSpeed)) / miles <
                                gxElapsedTime(lastLandmark)) {
                                lastLandmark = gxGetTime();
                                grDisplayMouse(grHIDE);
                                if (landmarkX < MAP_LEFT)
                                    gxVirtualDisplay(landmarks, MAP_LEFT - landmarkX - 1,
                                                   row[game->landmark] * LANDMARK_HEIGHT,
                                                   MAP_LEFT, 75, LANDMARK_WIDTH - 1 -
                                                   (MAP_LEFT - landmarkX) + MAP_LEFT,
                                                   104, gxSET);
                                else
                                    gxVirtualDisplay(landmarks, 0,
                                                   row[game->landmark] * LANDMARK_HEIGHT,
                                                   landmarkX, 75, landmarkX +
                                                   LANDMARK_WIDTH - 1, 104, gxSET);
                                grDisplayMouse(grSHOW);
                                landmarkX += 3;
                                if (wagon[0]->x - 120 <= landmarkX)
                                    landmarkX = wagon[0]->x - 120;
                            }
                        }
                        if (AT_LANDMARK && !game->rest) {
                            game->stopped = 1;
                            if (!logged && game->landmark) {
                                strcpy(text, OT_TRAIL_REACHED);
                                strcat(text, towns[game->landmark]);
                                strcat(text, ".");
                                AddJournal(game, journal, text, style);
                                logged = 1;
                            }
                            if (game->landmark != END_OF_TRAIL && !showingPicture) {
                                ShowLandmark(game->landmark);
                                PlayLandmarkMusic(game->landmark);
                                showingPicture = 1;
                            }
                        }
                        if (newDay)
                            DrawDay(game);
                        if (game->stopped && panelType != WARNING_PANEL &&
                            panelType != RIVER_PANEL) {
                            SetButton(GO_BUTTON, 1, controls);
                            ShowDialog(controls);
                            DrawReadings(game);
                            go = 1;
                            panelType = NO_PANEL;
                        }
                    }
                    break;
                case EXIT_PANEL:
                    i = ExitChoice(input, panel);
                    if (i) {
                        ClosePanel();
                        if (i == CANCEL_EXIT) {
                            redraw = 1;
                            if (AT_LANDMARK) {
                                panelType = NO_PANEL;
                                ShowLandmark(game->landmark);
                                PlayLandmarkMusic(game->landmark);
                                showingPicture = 1;
                                DrawReadings(game);
                                redraw = 0;
                            }
                        } else {
                            CloseTrail(controls, grass, landmarks, hills, wagonImage,
                                       weather, wagon, count, journal);
                            if (i == SAVE_AND_EXIT)
                                SaveJourney(game);
                            RESET_PALETTE();
                            if (exitRequest == EXIT_GAME)
                                done = BACK_TO_MENU;
                            else
                                done = LEAVE_GAME;
                        }
                    }
                    break;
                default:
                    break;
                }
            }
        } while (!reload && !done);
    }
    RESET_PALETTE();
    grSetEventMask(grENOEVENTS);
    return done;
}

/* Like the weather model, the month table counts January as zero. */
int FormatDate(struct Game *game, char *text)
{
    char number[6];
    char *months[] = { OT_MONTHS };

    strcpy(text, months[game->month]);
    strcat(text, " ");
    itoa(game->day, number, 10);
    strcat(text, number);
    strcat(text, ", ");
    itoa(game->year, number, 10);
    strcat(text, number);
    return 0;
}

/* The final music slot is for the burial panel. All other pieces are
   named for the corresponding landmark number. */
int PlayLandmarkMusic(int landmark)
{
    char number[4];
    long bytes;
    char name[20] = "LAND";
    struct ArchiveEntry entry;

    if (landmark < END_OF_TRAIL) {
        itoa(landmark, number, 10);
        strcat(name, number);
        strcat(name, ".XMI");
    } else
        strcpy(name, "DEATH.XMI");
    if (CheckMidiIn() && !(bytes = gxFindFile(&archive, name, &entry, gxFIRST))) {
        music = AllocateMemory(entry.size + 1);
        musicActive = 1;
        bytes = gxLibBuffer(&archive, name, 0L, entry.size, music);
        if (RegisterXmidi(music, bytes) && musicEnabled)
            PlaySequence(0);
    }
    return 0;
}

/* The animation points into the wagon image, so release it first. */
int FreeScenery(struct GXImage *grass, struct GXImage *landmarks,
                struct GXImage *hills, struct GXImage *wagonImage,
                struct GXImage *weather, struct Animation **wagon, int count)
{
    gxDestroyVirtual(weather);
    FreeMemory(weather);
    gxDestroyVirtual(landmarks);
    FreeMemory(landmarks);
    gxDestroyVirtual(hills);
    FreeMemory(hills);
    gxDestroyVirtual(grass);
    FreeMemory(grass);
    FreeAnimations(wagon, count);
    gxDestroyVirtual(wagonImage);
    FreeMemory(wagonImage);
    return 0;
}

/* Leave the trail screen without losing the party or journal entries. */
int CloseTrail(struct Dialog *controls, struct GXImage *grass, struct GXImage *landmarks,
               struct GXImage *hills, struct GXImage *wagonImage, struct GXImage *weather,
               struct Animation **wagon, int count, struct Dialog *journal)
{
    if (CheckMidiIn()) {
        MidiStop();
        if (musicActive) {
            FreeMemory(music);
            musicActive = 0;
        }
    }
    CloseDialog(controls);
    CloseDialog(journal);
    FreeScenery(grass, landmarks, hills, wagonImage, weather, wagon, count);
    return 0;
}

/* Palette changes repaint the landscape without reloading the picture.
   The snow cover takes priority over the grass and dry ground colors. */
int DrawDay(struct Game *game)
{
    int top;
    char text[20];

    if (screenDepth == 8) {
        if (game->snow) {
            palette256[GRASS][0] = 63;
            palette256[GRASS][1] = 63;
            palette256[GRASS][2] = 63;
        } else if (game->rain) {
            palette256[GRASS][0] = 17;
            palette256[GRASS][1] = 63;
            palette256[GRASS][2] = 1;
        } else {
            palette256[GRASS][0] = 61;
            palette256[GRASS][1] = 48;
            palette256[GRASS][2] = 0;
        }
        if (game->weather >= CLOUDY) {
            palette256[SKY][0] = 42;
            palette256[SKY][1] = 42;
            palette256[SKY][2] = 42;
        } else {
            palette256[SKY][0] = 25;
            palette256[SKY][1] = 54;
            palette256[SKY][2] = 63;
        }
        gxSetDisplayPalette(palette256);
    }
    grDisplayMouse(grHIDE);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(386, 54, 522, 54 + txChrHeight(), grFILL);
    FormatDate(game, text);
    txSetAlign(txCENTER, txTOP);
    txPutString(text, 452, 55);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(480, 197, 522, 213 + txChrHeight(), grFILL);
    txSetFont(fonts[1]);
    txSetColor(black, brown);
    txSetAlign(txRIGHT, txTOP);
    ltoa(LandmarkMileage(game->route, game->landmark) - game->distance, text, 10);
    strcat(text, OT_TRAIL_MILES);
    txPutString(text, 520, 197);
    ltoa(game->distance, text, 10);
    strcat(text, OT_TRAIL_MILES);
    txPutString(text, 520, 213);
    grDisplayMouse(grSHOW);
    DrawReadings(game);

    /* Each step on the thermometer fills six more rows. */
    grDisplayMouse(grHIDE);
    top = 140 - game->temperature * 6 + 1;
    grSetFillStyle(grFSOLID, colors[ALERT_COLOR], grOPAQUE);
    grDrawRect(467, top, 468, 140, grFILL);
    if (game->temperature != 5) {
        grSetFillStyle(grFSOLID, colors[WHITE], grOPAQUE);
        grDrawRect(467, 110, 468, top - 1, grFILL);
    }
    grDisplayMouse(grSHOW);
    return 0;
}

/* The smaller status area can change while the date stays the same. */
int DrawReadings(struct Game *game)
{
    char *pace[] = { OT_TRAIL_PACES };
    char *rations[] = { OT_TRAIL_RATIONS };
    char *health[] = { OT_HEALTH_RATINGS };
    char text[20];

    grDisplayMouse(grHIDE);
    txSetFont(fonts[1]);
    txSetColor(black, brown);
    txSetAlign(txRIGHT, txTOP);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(440, 261, 522, 323 + txChrHeight(), grFILL);
    txPutString(pace[game->pace], 520, 261);
    txPutString(rations[game->rations], 520, 274);
    itoa(game->food, text, 10);
    if (game->food < 100)
        txSetColor(colors[ALERT_COLOR], colors[BROWN]);
    strcat(text, OT_TRAIL_LBS);
    txPutString(text, 520, 287);
    txSetColor(colors[BLACK], colors[BROWN]);
    if (game->health > 104)
        txSetColor(colors[ALERT_COLOR], colors[BROWN]);
    txPutString(health[game->health / 35], 520, 299);
    txSetColor(colors[BLACK], colors[BROWN]);
    if (game->stopped)
        strcpy(text, OT_TRAIL_STOPPED);
    else if (game->rest) {
        txSetColor(colors[PAUSE_COLOR], colors[BROWN]);
        strcpy(text, OT_TRAIL_RESTING);
    } else if (game->delay) {
        txSetColor(colors[PAUSE_COLOR], colors[BROWN]);
        strcpy(text, OT_TRAIL_DELAYED);
    } else
        strcpy(text, OT_TRAIL_MOVING);
    txPutString(text, 520, 323);
    txSetColor(colors[BLACK], colors[BROWN]);
    txSetAlign(txLEFT, txTOP);
    grDisplayMouse(grSHOW);
    return 0;
}

/* The two optional stops at the forts give four routes. */
int LandmarkMileage(int route, int landmark)
{
    int miles[4][19] = { OT_ROUTE_MILES };

    return miles[route][landmark];
}

/* A tipped or sunken wagon can lose passengers as well as goods.
   The loss record has the same fields as a saved game. */
int ReportCrossing(int method, void *journal, struct Game *game, int depth,
                   int result, struct Dialog **message)
{
    int i, drowned, warning = 2;
    struct Game *lost;
    char number[10], action[10];
    int total = 0;
    struct Event event;
    char text[128];

    if (result == TIPPED || result == SANK) {
        lost = AllocateMemory(sizeof(*lost));
        lost->food = 0;
        lost->wheels = 0;
        lost->axles = 0;
        lost->tongues = 0;
        lost->bullets = 0;
        lost->clothing = 0;
        lost->oxen = 0;
        lost->money = 0;
        for (i = 0; i < PARTY_SIZE; i++)
            lost->condition[i] = HEALTHY;
        CrossingLosses(game, lost, depth, method);

        /* Only a zero total matters here. The journal lists each kind
           of loss separately and reports deaths in a separate entry. */
        total += lost->food;
        total += lost->wheels;
        total += lost->axles;
        total += lost->tongues;
        total += lost->bullets;
        total += lost->clothing;
        total += lost->oxen;
        total += lost->money;
        if (result == TIPPED)
            strcpy(action, OT_TRAIL_TIPPED);
        else
            strcpy(action, OT_TRAIL_SANK);

        drowned = 0;
        for (i = 0; i < PARTY_SIZE; i++)
            drowned += lost->condition[i] == DEAD;
        if (drowned) {
            itoa(drowned, number, 10);
            strcpy(text, number);
            strcat(text, OT_TRAIL_MEMBER);
            if (drowned != 1)
                strcat(text, "s");
            strcat(text, OT_TRAIL_DROWNED);
            AddJournal(game, journal, text, warning);
        }
        if (total) {
            strcpy(text, OT_TRAIL_WAGON);
            strcat(text, action);
            strcat(text, OT_TRAIL_LOST);
            event.food = lost->food;
            event.wheels = lost->wheels;
            event.axles = lost->axles;
            event.tongues = lost->tongues;
            event.bullets = lost->bullets;
            event.clothing = lost->clothing;
            event.oxen = lost->oxen;
            event.money = lost->money;
            ListSupplies(text, &event);
            strcat(text, ".");
            AddJournal(game, journal, text, warning);
        }
        if (total || drowned)
            ShowLosses(message, result, game, lost);
        else if (result == TIPPED)
            ShowWarning(message, WAGON_TIPPED, game, text);
        else
            ShowWarning(message, WAGON_SANK, game, text);
        FreeMemory(lost);
    }

    if (game->condition[0] == DEAD)
        return LOST_LEADER;
    else if (drowned)
        return LOST_PASSENGER;
    else
        return 0;
}

int LoadScenery(struct GXImage **wagonImage, struct GXImage **hills,
                struct GXImage **grass, struct GXImage **landmarks,
                struct GXImage **weather, int *count, struct Animation **wagon)
{
    /* The animation file gives the frames within the wagon picture. */
    LoadImage(wagonImage, "WAGONS.PCC");
    *count = LoadAnimations("WAGONS.ANI", wagon, *wagonImage);
    LoadImage(hills, "MAPMNT.PCC");
    LoadImage(grass, "MAPGRSS.PCC");
    LoadImage(landmarks, "LMARKS.PCC");
    LoadImage(weather, "WEATHER.PCC");
    return 0;
}
