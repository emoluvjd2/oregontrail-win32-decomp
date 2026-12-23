/* The game uses the same panel for notices, hunting results and losses
   during a river crossing. Each message stays up until a button is hit. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "game.h"

enum { WAGON_FULL, CARRY_LIMIT, BROUGHT_ALL };
enum { NEAR_TOWN = 2, BROKEN_WAGON = 4, WAGON_TIPPED = 10, WAGON_SANK = 11 };

int CheckWarning(struct Input *input, struct Dialog *panel)
{
    int done = 0;

    if (input)
        if (DialogChoice(input, panel) > 0)
            done = 1;
    return done;
}

/* Separate the amount shot from the amount brought back. A full wagon
   and the hunter's carrying limit give different explanations. */
int HuntingOutcome(struct Dialog **panel, int bullets, int shot,
                   int carried, int result)
{
    int x, y, left, top, right, bottom;
    char number[10], text[128];

    *panel = LoadDialog("WARN.CTR");
    ShowDialog(*panel);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txBASE);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(126, 33, 367, 230);
    x = 0;
    y = 0;
    txWrapString(OT_HUNT_OUTCOME, &x, &y);
    if (result == BROUGHT_ALL)
        strcpy(text, OT_HUNT_BROUGHT);
    else
        strcpy(text, OT_HUNT_SHOT);
    itoa(shot, number, 10);
    strcat(text, number);
    strcat(text, " pound");
    if (shot != 1)
        strcat(text, "s");
    strcat(text, OT_HUNT_USED);
    itoa(bullets, number, 10);
    strcat(text, number);
    strcat(text, " bullet");
    if (bullets != 1)
        strcat(text, "s");
    x = 0;
    y = 30;
    txWrapString(text, &x, &y);

    /* The first line reports the entire hunt. Only the follow-up
       message uses the smaller amount that fits in the wagon. */
    switch (result) {
    case BROUGHT_ALL:
        txWrapString(OT_HUNT_AGAIN, &x, &y);
        txWrapString(OT_HUNT_SCARCE, &x, &y);
        break;
    case WAGON_FULL:
        strcpy(text, OT_HUNT_FIT);
        itoa(carried, number, 10);
        strcat(text, number);
        strcat(text, " more pound");
        if (carried != 1)
            strcat(text, "s");
        txWrapString(text, &x, &y);
        txWrapString(OT_HUNT_WAGON, &x, &y);
        break;
    case CARRY_LIMIT:
        strcpy(text, OT_HUNT_CARRY);
        itoa(carried, number, 10);
        strcat(text, number);
        strcat(text, " pound");
        if (carried != 1)
            strcat(text, "s");
        txWrapString(text, &x, &y);
        txWrapString(OT_HUNT_BACK, &x, &y);
        break;
    }
    txSetViewPort(left, top, right, bottom);
    txSetAlign(txLEFT, txTOP);
    return 0;
}

/* Most warnings fit on their own. Hunting restrictions name the town,
   and a breakdown names the part the party will need to trade for. */
int ShowWarning(struct Dialog **panel, int kind, struct Game *game, char *town)
{
    int x, y, left, top, right, bottom;
    char text[128];
    char *messages[] = { OT_WARNINGS };
    char *parts[] = { "wheel", "axle", "tongue" };

    *panel = LoadDialog("WARN.CTR");
    ShowDialog(*panel);
    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txBASE);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(126, 33, 367, 230);
    x = 0;
    y = 40;
    grDisplayMouse(grHIDE);
    switch (kind) {
    case NEAR_TOWN:
        strcpy(text, messages[kind]);
        strcat(text, town);
        strcat(text, OT_CROWDED);
        txWrapString(text, &x, &y);
        break;
    case BROKEN_WAGON:
        strcpy(text, messages[kind]);
        strcat(text, parts[game->brokenPart - 1]);
        strcat(text, OT_CANNOT_FIX);
        strcat(text, OT_MUST_TRADE);
        txWrapString(text, &x, &y);
        break;
    case WAGON_TIPPED:
    case WAGON_SANK:
        /* A mishap without losses uses this short notice. */
        txWrapString(messages[kind], &x, &y);
        x = 0;
        y += 15;
        strcpy(text, OT_NO_INJURIES);
        strcat(text, OT_SAVED_SUPPLIES);
        txWrapString(text, &x, &y);
        break;
    default:
        txWrapString(messages[kind], &x, &y);
        break;
    }
    grDisplayMouse(grSHOW);
    txSetViewPort(left, top, right, bottom);
    txSetAlign(txLEFT, txTOP);
    return 0;
}

int ShowLosses(struct Dialog **panel, int sank, struct Game *game,
               struct Game *lost);
int LossLine(char *text, int y);

/* The loss record uses the same fields as the game. It holds the
   missing quantities and marks the travelers who drowned. */
int ShowLosses(struct Dialog **panel, int sank, struct Game *game,
               struct Game *lost)
{
    int i, y, length, shift;
    char text[128];

    *panel = LoadDialog("WARN.CTR");
    ShowDialog(*panel);
    txSetFont(fonts[1]);
    txSetColor(black, brown);
    /* Each y coordinate marks the baseline of one line of losses. */
    txSetAlign(txLEFT, txBASE);
    strcpy(text, OT_YOUR_WAGON);
    if (!sank)
        strcat(text, "tipped");
    else
        strcat(text, "sank");
    strcat(text, OT_WHILE_CROSSING);
    txPutString(text, 120, 45);

    y = 65;
    txPutString(OT_YOU_LOST, 120, y);
    if (lost->condition[0] == DEAD) {
        strcpy(text, OT_ALL_DIED);
        y = LossLine(text, y);
    } else {
        for (i = 0; i < PARTY_SIZE; i++) {
            if (lost->condition[i] == DEAD) {
                strcpy(text, game->name[i]);
                strcat(text, OT_DROWNED);
                y = LossLine(text, y);
            }
        }
    }
    if (lost->oxen) {
        itoa(lost->oxen, text, 10);
        strcat(text, " ox");
        if (lost->oxen > 1)
            strcat(text, "en");
        y = LossLine(text, y);
    }
    if (lost->clothing) {
        itoa(lost->clothing, text, 10);
        strcat(text, " set");
        if (lost->clothing > 1)
            strcat(text, "s");
        strcat(text, " of clothing");
        y = LossLine(text, y);
    }
    if (lost->bullets) {
        itoa(lost->bullets, text, 10);
        strcat(text, " bullet");
        if (lost->bullets > 1)
            strcat(text, "s");
        y = LossLine(text, y);
    }
    if (lost->wheels) {
        itoa(lost->wheels, text, 10);
        strcat(text, " wagon wheel");
        if (lost->wheels > 1)
            strcat(text, "s");
        y = LossLine(text, y);
    }
    if (lost->axles) {
        itoa(lost->axles, text, 10);
        strcat(text, " wagon axle");
        if (lost->axles > 1)
            strcat(text, "s");
        y = LossLine(text, y);
    }
    if (lost->tongues) {
        itoa(lost->tongues, text, 10);
        strcat(text, " wagon tongue");
        if (lost->tongues > 1)
            strcat(text, "s");
        y = LossLine(text, y);
    }
    if (lost->food) {
        itoa(lost->food, text, 10);
        strcat(text, " pound");
        if (lost->food > 1)
            strcat(text, "s");
        strcat(text, " of food");
        y = LossLine(text, y);
    }

    /* Convert cents to a dollar amount, shifting the digits right to
       insert the decimal point and optional thousands separator. */
    if (lost->money) {
        ltoa(lost->money, text, 10);
        length = strlen(text);
        if (length == 1) {
            text[4] = text[1];
            text[3] = text[0];
            text[2] = '0';
            text[1] = '.';
        } else {
            shift = 2 + (length > 5);
            i = length;
            while (i > -1) {
                text[i + shift] = text[i];
                if (i == length - 2) {
                    shift--;
                    text[i + shift] = '.';
                }
                if (length > 5 && i == length - 5) {
                    shift--;
                    text[i + shift] = ',';
                }
                i--;
            }
        }
        text[0] = '$';
        y = LossLine(text, y);
    }
    return 0;
}

int LossLine(char *text, int y)
{
    txPutString(text, 180, y);
    y += 12;
    return y;
}

int CloseWarning(struct Dialog *panel)
{
    CloseDialog(panel);
    return 0;
}
