/* General stores in Independence and at the forts along the trail. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "game.h"
#include "dialog.h"
#include "screen.h"

/* Borland's stdlib.h normally replaces atoi with a cast of atol.
   The store calls the int routine except when computing subtotals. */
#undef atoi

enum { BUY = 10, CANCEL, HELP };
enum {
    OXEN = 20, CLOTHES, AMMUNITION, WHEELS, AXLES, TONGUES, FOOD,
    ITEM_COUNT = FOOD - OXEN + 1, BOX_SIZE = 20
};
enum { FIRST_ROW = 238, ROW_HEIGHT = 18, TOTAL_X = 578 };

/* The first purchase describes a total, later purchases an addition. */
int WagonFull(int starting, int quantity, char *item)
{
    int x = 0, y = 0;
    char more[] = "more ";
    char text[130];

    if (starting)
        more[0] = 0;
    sprintf(text, OT_WAGON_FULL, quantity, more, item);
    txWrapString(text, &x, &y);
    return 0;
}

int Store(int starting, struct Game *game);
int FormatMoney(long cents, char *text);

int Store(int starting, struct Game *game)
{
    int i, left, top, right, bottom, x, y;
    int choice, bought, canceled, quantity;
    long total, cost;
    struct Dialog *panel, *notice;
    char amount[10];
    /* Prices are in cents. Each landmark has its own percentage of the
       initial price, even when the landmark itself has no store. */
    long price[] = { 2000, 1000, 200, 1000, 1000, 1000, 20 };
    int limit[] = { 20, MAX_CLOTHING, 99, MAX_PARTS, MAX_PARTS, MAX_PARTS, MAX_FOOD };
    int stock[ITEM_COUNT];
    long percent[] = {
        100, 100, 100, 125, 125, 150, 150, 150, 175,
        175, 175, 200, 200, 225, 250, 250, 250, 250
    };
    struct Input input;
    struct Font numbers, small;
    char text[130];
    char *stores[] = { OT_STORES };

    grSetMouseStyle(grCTIME, colors[WHITE]);
    if (starting) {
        game->oxen = 0;
        game->food = 0;
        game->clothing = 0;
        game->bullets = 0;
        game->wheels = 0;
        game->axles = 0;
        game->tongues = 0;
        game->month = 0;
        game->landmark = 0;
    }
    /* Ammunition is sold by the box. A partial box still takes one
       space when the store checks how much the wagon can carry. */
    stock[0] = game->oxen;
    stock[1] = game->clothing;
    stock[2] = (game->bullets + BOX_SIZE - 1) / BOX_SIZE;
    stock[3] = game->wheels;
    stock[4] = game->axles;
    stock[5] = game->tongues;
    stock[6] = game->food;
    for (i = 0; i < ITEM_COUNT; i++)
        price[i] = price[i] * percent[game->landmark] / 100;
    bought = 0;
    canceled = 0;
    txRomFont(imageMemory, txTXT8X16, &numbers);
    txLibFont(imageMemory, &archive, "SMALL.GFT", &small);
    if (starting)
        panel = LoadDialog("STORE1.CTR");
    else
        panel = LoadDialog("STORE2.CTR");

    do {
        total = 0;
        grDisplayMouse(grHIDE);
        ShowImage("STORE.PCC", 31, 31);
        strcpy(text, stores[game->landmark]);
        strcat(text, " General Store");
        txSetFont(&small);
        txSetColor(colors[BLACK], colors[BROWN]);
        txSetAlign(txCENTER, txTOP);
        txPutString(text, 396, 185);
        ShowDialog(panel);

        /* At the first store show wagon limits. At later stops show
           what the party already owns in the same column. */
        txSetFont(&numbers);
        txSetColor(colors[BLACK], colors[BROWN]);
        txSetAlign(txRIGHT, txTOP);
        for (i = 0; i < ITEM_COUNT; i++) {
            if (starting)
                itoa(limit[i], amount, 10);
            else
                itoa(stock[i], amount, 10);
            txPutString(amount, 256, FIRST_ROW + i * ROW_HEIGHT);
            FormatMoney(price[i], amount);
            txPutString(amount, 500, FIRST_ROW + i * ROW_HEIGHT);
            cost = price[i] * (int)atol(FieldText(i + OXEN, panel));
            total += cost;
            FormatMoney(cost, amount);
            txPutString(amount, TOTAL_X, FIRST_ROW + i * ROW_HEIGHT);
        }
        FormatMoney(total, amount);
        txPutString(amount, TOTAL_X, 370);
        FormatMoney(game->money, amount);
        txPutString(amount, TOTAL_X, 388);
        grSetMouseStyle(grCARROW, colors[WHITE]);
        grDisplayMouse(grSHOW);
        grSetEventMask(PRESS_EVENTS);

        /* The order remains editable. Recompute every subtotal when
           the dialog handles a click or keystroke. The original checks
           choice even before the first successful input read. */
        do {
            if (!grGetEvent(&input)) {
                choice = DialogChoice(&input, panel);
                total = 0;
                txSetFont(&numbers);
                txSetColor(colors[BLACK], colors[BROWN]);
                grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
                grDisplayMouse(grHIDE);
                for (i = OXEN; i <= FOOD; i++) {
                    cost = price[i - OXEN] * (int)atol(FieldText(i, panel));
                    total += cost;
                    FormatMoney(cost, amount);
                    grDrawRect(503, FIRST_ROW - 1 + (i - OXEN) * ROW_HEIGHT,
                          TOTAL_X, FIRST_ROW + 15 + (i - OXEN) * ROW_HEIGHT, grFILL);
                    txSetAlign(txRIGHT, txTOP);
                    txPutString(amount, TOTAL_X, FIRST_ROW + (i - OXEN) * ROW_HEIGHT);
                }
                FormatMoney(total, amount);
                txSetAlign(txRIGHT, txTOP);
                grDrawRect(503, 369, TOTAL_X, 385, grFILL);
                txPutString(amount, TOTAL_X, 370);
                grDisplayMouse(grSHOW);
            }
            BlinkCursor(panel);
            if (choice == CANCEL || choice == EXIT_GAME || choice == QUIT_TO_DOS)
                canceled = 1;
        } while (choice != BUY && choice != CANCEL && choice != HELP &&
                 choice != EXIT_GAME && choice != QUIT_TO_DOS);

        if (!canceled) {
            if (choice == HELP) {
                bought = 0;
                choice = 0;
                /* The original restores these bounds even if no wagon
                   warning has saved a text window yet. */
                txSetViewPort(left, top, right, bottom);
                grDisplayMouse(grSHOW);
                grSetMouseStyle(grCTIME, colors[WHITE]);
                notice = LoadDialog("STOHELP.CTR");
                grSetMouseStyle(grCARROW, colors[WHITE]);
                RunDialog(notice);
                CloseDialog(notice);
            } else if (starting && (!atoi(FieldText(OXEN, panel)) ||
                                    !atoi(FieldText(FOOD, panel)))) {
                grSetMouseStyle(grCTIME, colors[WHITE]);
                notice = LoadDialog("MUSTBUY.CTR");
                grSetMouseStyle(grCARROW, colors[WHITE]);
                RunDialog(notice);
                CloseDialog(notice);
                bought = 0;
                choice = 0;
            } else if (game->money < total) {
                grSetMouseStyle(grCTIME, colors[WHITE]);
                notice = LoadDialog("TOOMUCH.CTR");
                grSetMouseStyle(grCARROW, colors[WHITE]);
                RunDialog(notice);
                CloseDialog(notice);
                bought = 0;
                choice = 0;
            } else {
                /* Report only the first item over its limit. The
                   order is kept so the player can correct it. */
                bought = 1;
                for (i = OXEN; i <= FOOD; i++) {
                    quantity = atoi(FieldText(i, panel));
                    if (limit[i - OXEN] - stock[i - OXEN] < quantity && bought) {
                        grDisplayMouse(grHIDE);
                        grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
                        grDrawRect(31, 31, 606, 447, grFILL);
                        txSetFont(&small);
                        txSetColor(colors[BLACK], colors[BROWN]);
                        txSetAlign(txLEFT, txTOP);
                        txGetViewPort(&left, &top, &right, &bottom);
                        txSetViewPort(50, 220, 590, 360);
                        x = 0;
                        y = 0;
                        switch (i) {
                        case OXEN:
                            sprintf(text, OT_NOT_ENOUGH_GRASS, quantity);
                            if (!starting)
                                strcat(text, OT_MORE_OXEN);
                            strcat(text, OT_BUY_FEWER_OXEN);
                            txWrapString(text, &x, &y);
                            break;
                        case CLOTHES:
                            WagonFull(starting, quantity, "sets of clothing");
                            break;
                        case AMMUNITION:
                            WagonFull(starting, quantity, "boxes of bullets");
                            break;
                        case WHEELS:
                            WagonFull(starting, quantity, "wagon wheels");
                            break;
                        case AXLES:
                            WagonFull(starting, quantity, "wagon axles");
                            break;
                        case TONGUES:
                            WagonFull(starting, quantity, "wagon tongues");
                            break;
                        case FOOD:
                            WagonFull(starting, quantity, "pounds of food");
                            break;
                        }
                        bought = 0;
                        choice = 0;
                        txSetViewPort(left, top, right, bottom);
                        notice = LoadDialog("OKAY.CTR");
                        grDisplayMouse(grSHOW);
                        RunDialog(notice);
                        CloseDialog(notice);
                    }
                }
                if (bought) {
                    game->oxen += atoi(FieldText(OXEN, panel));
                    game->food += atoi(FieldText(FOOD, panel));
                    game->clothing += atoi(FieldText(CLOTHES, panel));
                    game->bullets += atoi(FieldText(AMMUNITION, panel)) * BOX_SIZE;
                    game->wheels += atoi(FieldText(WHEELS, panel));
                    game->axles += atoi(FieldText(AXLES, panel));
                    game->tongues += atoi(FieldText(TONGUES, panel));
                    game->money -= total;
                }
            }
        }
    } while (!bought && !canceled);
    CloseDialog(panel);
    txFreeFont(&numbers);
    txFreeFont(&small);
    grSetEventMask(grENOEVENTS);
    if (canceled) {
        if (choice == CANCEL)
            return 0;
        return choice;
    }
    return bought;
}

/* Insert the currency punctuation from right to left, moving the
   terminator as well. Amounts under a dollar omit the leading zero. */
int FormatMoney(long cents, char *text)
{
    int length, shift, i;

    ltoa(cents, text, 10);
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
    return 0;
}
