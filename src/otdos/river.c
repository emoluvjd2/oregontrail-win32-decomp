/* Decisions at the four river crossings and the three forks in the trail. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "game.h"

enum { RIVER_PANEL, HELP_PANEL, FORK_PANEL };
enum {
    WAIT_FOR_CHOICE, TAKE_TRAIL, RAFT = 3, CROSS_RIVER,
    NEED_CLOTHES, NEED_TOLL, NEED_FARE
};
enum { FERRY_FARE = 500, ROAD_TOLL = 500, GUIDE_FEE = 3 };

static int currentPanel;

int OpenRiver(struct Dialog **panel, struct Game *game, int *depth);
int ShowRiver(struct Dialog **panel, struct Game *game);
int ShowFork(struct Dialog **panel, int landmark);
int RiverChoice(struct Input *input, struct Dialog **panel,
                struct Game *game, int *method, void *journal);
int RiverHelp(struct Dialog **panel, int landmark);

/* A landmark without a decision leaves the regular travel panel open. */
int OpenRiver(struct Dialog **panel, struct Game *game, int *depth)
{
    int result = TAKE_TRAIL;

    switch (game->landmark) {
    case KANSAS_RIVER:
    case BIG_BLUE_RIVER:
    case GREEN_RIVER:
    case SNAKE_RIVER:
        *depth = ShowRiver(panel, game);
        result = CROSS_RIVER;
        break;
    case SOUTH_PASS:
    case GRANDE_RONDE:
    case THE_DALLES:
        ShowFork(panel, game->landmark);
        break;
    default:
        result = 0;
    }
    return result;
}

/* Pay for a crossing before handing control back to the travel loop.
   Route decisions go into the journal here. The crossing itself gets
   its own journal entry after the wagon reaches the opposite bank. */
int RiverChoice(struct Input *input, struct Dialog **panel,
                struct Game *game, int *method, void *journal)
{
    int result = WAIT_FOR_CHOICE;
    int choice, depth;
    char entry[128] = OT_TRAIL_CHOSEN;

    if (input) {
        choice = DialogChoice(input, *panel);
        if (currentPanel == HELP_PANEL) {
            if (choice > 0) {
                CloseDialog(*panel);
                OpenRiver(panel, game, &depth);
            }
        } else if (choice > 0) {
            switch (game->landmark) {
            case KANSAS_RIVER:
            case GREEN_RIVER:
                result = CROSS_RIVER;
                switch (choice) {
                case 4:
                    CloseDialog(*panel);
                    RiverHelp(panel, game->landmark);
                    result = WAIT_FOR_CHOICE;
                    break;
                case 1:
                    *method = FORD;
                    break;
                case 2:
                    *method = CAULK;
                    break;
                case 3:
                    *method = FERRY;
                    if (game->money < FERRY_FARE)
                        result = NEED_FARE;
                    else
                        game->money -= FERRY_FARE;
                    break;
                }
                break;
            case BIG_BLUE_RIVER:
                /* The Big Blue offers no ferry. Its third button opens help. */
                result = CROSS_RIVER;
                switch (choice) {
                case 3:
                    CloseDialog(*panel);
                    RiverHelp(panel, game->landmark);
                    result = WAIT_FOR_CHOICE;
                    break;
                case 1:
                    *method = FORD;
                    break;
                case 2:
                    *method = CAULK;
                    break;
                }
                break;
            case SOUTH_PASS:
                game->route = choice - 1;
                if (game->route) {
                    strcat(entry, OT_TO_GREEN_RIVER);
                    game->landmark++;
                } else
                    strcat(entry, OT_TO_BRIDGER);
                result = TAKE_TRAIL;
                break;
            case GRANDE_RONDE:
                /* Remember whether the first shortcut was taken when
                   bypassing the second fort. */
                if (game->route == BOTH_FORTS && choice == 2) {
                    game->route = SKIP_WALLA_WALLA;
                    game->landmark++;
                }
                if (game->route == SKIP_BRIDGER && choice == 2) {
                    game->route = SKIP_BOTH;
                    game->landmark++;
                }
                if (choice == 1)
                    strcat(entry, OT_TO_WALLA_WALLA);
                else
                    strcat(entry, OT_TO_DALLES);
                result = TAKE_TRAIL;
                break;
            case SNAKE_RIVER:
                result = CROSS_RIVER;
                switch (choice) {
                case 4:
                    CloseDialog(*panel);
                    RiverHelp(panel, game->landmark);
                    result = WAIT_FOR_CHOICE;
                    break;
                case 1:
                    *method = FORD;
                    break;
                case 2:
                    *method = CAULK;
                    break;
                case 3:
                    *method = HIRE_GUIDE;
                    if (game->clothing < GUIDE_FEE)
                        result = NEED_CLOTHES;
                    else
                        game->clothing -= GUIDE_FEE;
                    break;
                }
                break;
            case THE_DALLES:
                if (choice == 1) {
                    if (game->money < ROAD_TOLL)
                        result = NEED_TOLL;
                    else {
                        game->money -= ROAD_TOLL;
                        strcat(entry, OT_TO_BARLOW);
                        result = TAKE_TRAIL;
                    }
                } else {
                    strcpy(entry, OT_GO_RAFTING);
                    result = RAFT;
                }
                break;
            default:
                break;
            }
            if (result == TAKE_TRAIL || result == RAFT)
                AddJournal(game, journal, entry, 0);
        }
    }
    return result;
}

/* Help covers both panes. Restore the background and dividing stripe. */
int ClearRiver(void)
{
    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, brown, grOPAQUE);
    grDrawRect(117, 33, 377, 415, grFILL);
    grSetFillStyle(grFSOLID, black, grOPAQUE);
    grDrawRect(116, 233, 377, 235, grFILL);
    grSetFillStyle(grFSOLID, colors[RED], grOPAQUE);
    grDrawRect(116, 234, 377, 234, grFILL);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Ford and caulk are always possible. Explain the third method only
   at crossings where the player can choose it. */
int RiverHelp(struct Dialog **panel, int landmark)
{
    int x, y, left, top, right, bottom;

    *panel = LoadDialog("RIVHELP.CTR");
    ShowDialog(*panel);
    grDisplayMouse(grHIDE);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(126, 33, 367, 400);
    txSetAlign(txCENTER, txTOP);
    txPutString(OT_RIVER_HELP, 120, 0);
    txSetAlign(txLEFT, txTOP);
    x = 0;
    y = 20;
    txWrapString(OT_FORD_LINE1, &x, &y);
    txWrapString(OT_FORD_LINE2, &x, &y);
    txWrapString(OT_FORD_LINE3, &x, &y);
    x = 0;
    y += 20;
    txWrapString(OT_CAULK_LINE1, &x, &y);
    txWrapString(OT_CAULK_LINE2, &x, &y);
    txWrapString(OT_CAULK_LINE3, &x, &y);
    if (landmark == KANSAS_RIVER || landmark == GREEN_RIVER) {
        x = 0;
        y += 20;
        txWrapString(OT_FERRY_LINE1, &x, &y);
        txWrapString(OT_FERRY_LINE2, &x, &y);
        txWrapString(OT_FERRY_LINE3, &x, &y);
        txWrapString(OT_FERRY_LINE4, &x, &y);
    }
    if (landmark == SNAKE_RIVER) {
        x = 0;
        y += 20;
        txWrapString(OT_HIRE_LINE1, &x, &y);
        txWrapString(OT_HIRE_LINE2, &x, &y);
        txWrapString(OT_HIRE_LINE3, &x, &y);
    }
    txSetViewPort(left, top, right, bottom);
    grDisplayMouse(grSHOW);
    currentPanel = HELP_PANEL;
    return 0;
}

/* Rain adds to the usual dimensions. Width is in feet, but the game
   stores depth in half feet and only converts it for display. */
int ShowRiver(struct Dialog **panel, struct Game *game)
{
    int x, y, left, top, right, bottom;
    int depth, width;
    char number[10];

    depth = game->rain / 25;
    width = game->rain * 3 / 20;
    switch (game->landmark) {
    case KANSAS_RIVER:
        depth += 2;
        width += 600;
        *panel = LoadDialog("RIVER1.CTR");
        break;
    case BIG_BLUE_RIVER:
        depth += 2;
        width += 220;
        *panel = LoadDialog("RIVER2.CTR");
        break;
    case GREEN_RIVER:
        depth += 40;
        width += 400;
        *panel = LoadDialog("RIVER1.CTR");
        break;
    case SNAKE_RIVER:
        depth += 12;
        width += 1000;
        *panel = LoadDialog("RIVER3.CTR");
        break;
    }
    ShowDialog(*panel);
    grDisplayMouse(grHIDE);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txTOP);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(126, 33, 367, 230);
    x = 0;
    y = 0;
    txWrapString(OT_MUST_CROSS, &x, &y);
    txWrapString(OT_RIVER_SIZE, &x, &y);
    itoa(width, number, 10);
    txWrapString(number, &x, &y);
    txWrapString(OT_RIVER_WIDTH, &x, &y);
    /* The low bit gives the fractional part without floating point. */
    itoa(depth / 2, number, 10);
    strcat(number, ".");
    if (depth & 1)
        strcat(number, "5");
    else
        strcat(number, "0");
    txWrapString(number, &x, &y);
    txWrapString(OT_RIVER_DEPTH, &x, &y);
    txSetViewPort(left, top, right, bottom);
    currentPanel = RIVER_PANEL;
    grDisplayMouse(grSHOW);
    return depth;
}

/* Two forks let the party skip a fort. At The Dalles the player
   chooses between the toll road and rafting down the Columbia. */
int ShowFork(struct Dialog **panel, int landmark)
{
    if (landmark == THE_DALLES)
        *panel = LoadDialog("SPLIT2.CTR");
    else
        *panel = LoadDialog("SPLIT1.CTR");
    ShowDialog(*panel);
    grDisplayMouse(grHIDE);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txTOP);
    switch (landmark) {
    case SOUTH_PASS:
        txPutString(OT_BRIDGER_LINE1, 180, 110);
        txPutString(OT_BRIDGER_LINE2, 180, 125);
        txPutString(OT_GREEN_LINE1, 180, 165);
        txPutString(OT_GREEN_LINE2, 180, 180);
        break;
    case GRANDE_RONDE:
        txPutString(OT_WALLA_LINE1, 180, 110);
        txPutString(OT_WALLA_LINE2, 180, 125);
        txPutString(OT_DALLES_SHORTCUT, 180, 165);
        break;
    case THE_DALLES:
        txPutString(OT_TAKE_BARLOW, 180, 110);
        txPutString(OT_RAFT_DOWN, 180, 165);
        break;
    }
    currentPanel = FORK_PANEL;
    grDisplayMouse(grSHOW);
    return 0;
}

int CloseRiver(struct Dialog *panel)
{
    if (currentPanel != FORK_PANEL)
        ClearRiver();
    CloseDialog(panel);
    return 0;
}
