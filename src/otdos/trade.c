/* Trade requests, offers and storage limits at a stop on the trail. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "game.h"
#include "otalloc.h"
#include "screen.h"

enum { request, emptyRequest, offer, unavailable, overLimit };
enum { goodsGroup = 1, cancel = 9, ask = 10, quantityField = 20 };
enum { accept = 1 };
enum { OXEN, CLOTHES, BULLETS, WHEELS, AXLES, TONGUES, FOOD, DOLLARS, GOOD_COUNT };
enum { TRADE_MAX_OXEN = 20, TRADE_MAX_BULLETS = 1980 };

/* Play resets the radio selection at the start of a journey. The
   remaining state lasts only until the player leaves the trade dialog. */
static int stage;
static long payment;
static int give;
static long quantity;
static int want;

int ChooseTrade(struct Input *input, struct Dialog **panel, void *journal, struct Game *game);
int CheckTrade(struct Game *game, int item, long amount, char *message);
int FindOffer(struct Game *game, int item, long amount, int *costItem, long *cost, long *stock);
int ShowTrader(void);
int TradeWarning(char *message);
int AppendGoods(char *message, int item, long amount);
int TradeText(char *message, int startX, int startY);

int ChooseTrade(struct Input *input, struct Dialog **panel, void *journal, struct Game *game)
{
    int done = 0, choice;
    long stock;
    char message[128];

    if (input) {
        switch (stage) {
        case emptyRequest:
            if (DialogChoice(input, *panel) > 0)
                done = 1;
            break;
        case request:
            choice = DialogChoice(input, *panel);
            if (choice == ask) {
                tradeSelection = want = GetRadio(goodsGroup, *panel) - 1;
                /* Borland's atoi macro narrows atol to an int first. */
                if ((quantity = atoi(FieldText(quantityField, *panel))) != 0) {
                    if (want == DOLLARS)
                        quantity *= 100;
                    CloseDialog(*panel);
                    grDisplayMouse(grHIDE);
                    if (CheckTrade(game, want, quantity, message))
                        stage = overLimit;
                    else {
                        if (gxGetRandom(100) > 50)
                            stage = unavailable;
                        else
                            stage = FindOffer(game, want, quantity, &give, &payment, &stock);
                        ShowTrader();
                    }
                    switch (stage) {
                    case overLimit:
                        *panel = LoadDialog("OVERTRAD.CTR");
                        ShowDialog(*panel);
                        TradeWarning(message);
                        break;
                    case unavailable:
                        *panel = LoadDialog("NOTRADE.CTR");
                        ShowDialog(*panel);
                        strcpy(message, OT_TRADE_NONE);
                        AppendGoods(message, want, quantity);
                        strcat(message, OT_TO_SPARE);
                        TradeText(message, 0, 0);
                        break;
                    case offer:
                        *panel = LoadDialog("OKTRADE.CTR");
                        ShowDialog(*panel);
                        strcpy(message, OT_TRADE_OFFER);
                        AppendGoods(message, want, quantity);
                        strcat(message, OT_TRADE_FOR);
                        AppendGoods(message, give, payment);
                        strcat(message, OT_TRADE_DEAL);
                        TradeText(message, 0, 0);
                        strcpy(message, OT_TRADE_HAVE);
                        AppendGoods(message, give, stock);
                        strcat(message, OT_TRADE_END);
                        TradeText(message, 0, 140);
                        break;
                    }
                    grDisplayMouse(grSHOW);
                } else {
                    stage = emptyRequest;
                    CloseDialog(*panel);
                    *panel = LoadDialog("TRADEWARN.CTR");
                    ShowDialog(*panel);
                }
            } else if (choice == cancel)
                done = 1;
            break;
        case overLimit:
            if (DialogChoice(input, *panel) > 0)
                done = 1;
            break;
        case offer:
            if ((choice = DialogChoice(input, *panel)) > 0) {
                done = 1;
                if (choice == accept) {
                    strcpy(message, OT_TRADED);
                    AppendGoods(message, give, payment);
                    strcat(message, OT_TRADE_FOR);
                    AppendGoods(message, want, quantity);
                    strcat(message, ".");
                    AddJournal(game, journal, message, 0);

                    switch (want) {
                    case OXEN:
                        game->oxen += quantity;
                        break;
                    case CLOTHES:
                        game->clothing += quantity;
                        break;
                    case BULLETS:
                        game->bullets += quantity;
                        break;
                    case WHEELS:
                        game->wheels += quantity;
                        break;
                    case AXLES:
                        game->axles += quantity;
                        break;
                    case TONGUES:
                        game->tongues += quantity;
                        break;
                    case FOOD:
                        game->food += quantity;
                        break;
                    case DOLLARS:
                        game->money += quantity;
                        break;
                    }
                    switch (give) {
                    case OXEN:
                        game->oxen -= payment;
                        break;
                    case CLOTHES:
                        game->clothing -= payment;
                        break;
                    case BULLETS:
                        game->bullets -= payment;
                        break;
                    case WHEELS:
                        game->wheels -= payment;
                        break;
                    case AXLES:
                        game->axles -= payment;
                        break;
                    case TONGUES:
                        game->tongues -= payment;
                        break;
                    case FOOD:
                        game->food -= payment;
                        break;
                    case DOLLARS:
                        game->money -= payment;
                        break;
                    }
                }
            }
            break;
        case unavailable:
            /* The original input switch skips DialogChoice here.
               The no-offer panel gets no button handling in this routine. */
            break;
        }
    } else if (stage == request)
        BlinkCursor(*panel);
    return done;
}

int OpenTrade(struct Dialog **panel)
{
    *panel = LoadDialog("TRADE.CTR");
    ShowDialog(*panel);
    SelectRadio(goodsGroup, tradeSelection + 1, *panel);
    stage = request;
    return 0;
}

int CloseTrade(struct Dialog *panel)
{
    CloseDialog(panel);
    return 0;
}

/* Prices are cents per unit. A dollar stays worth 100 cents even as
   the cost of all other goods rises farther along the trail. */
int FindOffer(struct Game *game, int item, long amount, int *costItem, long *cost, long *stock)
{
    int i, done, adjustment;
    long wantedPrice, offeredPrice, units;
    int result = offer;
    int available[GOOD_COUNT], owned[GOOD_COUNT];
    long price[GOOD_COUNT] = { 2000, 1000, 10, 1000, 1000, 1000, 20, 100 };
    long percent[18] = { 100, 100, 100, 125, 125, 150, 150, 150, 175, 175, 175, 200, 200, 225, 250, 250, 250, 250 };

    done = 0;
    owned[OXEN] = game->oxen;
    owned[CLOTHES] = game->clothing;
    owned[BULLETS] = game->bullets;
    owned[WHEELS] = game->wheels;
    owned[AXLES] = game->axles;
    owned[TONGUES] = game->tongues;
    owned[FOOD] = game->food;
    owned[DOLLARS] = game->money / 100;
    for (i = 0; i < GOOD_COUNT; i++) {
        price[i] = percent[game->landmark] * price[i] / 100;
        available[i] = 1;
    }
    price[DOLLARS] = 100;
    available[item] = 0;
    while (!done) {
        do {
            *costItem = gxGetRandom(GOOD_COUNT);
        } while (*costItem == item);
        wantedPrice = price[item];
        offeredPrice = price[*costItem];
        units = amount * wantedPrice / offeredPrice;
        if (item == DOLLARS)
            units /= 100;

        /* Vary the asking price by up to twenty percent. The party
           may trade all of any other item, but must keep one ox. */
        adjustment = gxGetRandom(41) + 80;
        *cost = units * adjustment / 100;
        if (*cost < 1)
            *cost = 1;
        if (owned[*costItem] > *cost || (*costItem != OXEN && owned[*costItem] == *cost)) {
            done = 1;
            if (*costItem != DOLLARS)
                *stock = owned[*costItem];
            else
                *stock = game->money;
        } else {
            /* Count the goods still untried. A later draw can pick
               the same item again, even after this attempt failed. */
            available[*costItem] = 0;
            *cost = 0;
            for (i = 0; i <= DOLLARS; i++)
                *cost += available[i];
            if (!*cost) {
                done = 1;
                result = unavailable;
            }
        }
    }
    if (*costItem == DOLLARS)
        *cost = 100 * *cost;
    return result;
}

/* Use one of the same nine portraits shown in conversations. */
int ShowTrader(void)
{
    char name[] = "TALK0.PCC";
    struct GXImage *image;

    name[4] = gxGetRandom(9) + '1';
    LoadImage(&image, name);
    gxVirtualDisplay(image, 0, 0, 116, 32, 377, 232, 0);
    gxDestroyVirtual(image);
    FreeMemory(image);
    return 0;
}

/* Append one price or quantity to the sentence under construction.
   As in the store, insert the dollar sign and punctuation backwards. */
int AppendGoods(char *message, int item, long amount)
{
    int length, shift, i;
    char *goods[GOOD_COUNT] = { OT_TRADE_GOODS };
    char text[26];

    ltoa(amount, text, 10);
    if (item == DOLLARS) {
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
    } else {
        strcat(message, text);
        strcat(message, " ");
        strcpy(text, goods[item]);
        if (amount > 1) {
            switch (item) {
            case OXEN:
                strcat(text, "en");
                break;
            case CLOTHES:
                strcpy(text, OT_TRADE_CLOTHING);
                break;
            case FOOD:
                strcpy(text, OT_TRADE_FOOD);
                break;
            default:
                strcat(text, "s");
                break;
            }
        }
    }
    strcat(message, text);
    return 0;
}

/* Fit the offer in the narrow column beside the portrait. */
int TradeText(char *message, int startX, int startY)
{
    int x, y, left, top, right, bottom;

    txSetFont(fonts[1]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txTOP);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(265, 50, 365, 230);
    x = startX;
    y = startY;
    txWrapString(message, &x, &y);
    txSetViewPort(left, top, right, bottom);
    return 0;
}

/* A failed trade uses the entire panel in place of the portrait. */
int TradeWarning(char *message)
{
    int x, y, left, top, right, bottom;

    txSetFont(fonts[2]);
    txSetColor(black, brown);
    txSetAlign(txLEFT, txBASE);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(126, 33, 367, 230);
    x = 0;
    y = 60;
    txWrapString(message, &x, &y);
    txSetViewPort(left, top, right, bottom);
    txSetAlign(txLEFT, txTOP);
    return 0;
}

/* Unlike other goods, oxen are limited by grazing space. Trade uses
   a different ammunition limit from the store. Cash has no limit. */
int CheckTrade(struct Game *game, int item, long amount, char *message)
{
    int full = 0;

    strcpy(message, OT_TRADE_SPACE);
    switch (item) {
    case OXEN:
        full = game->oxen + amount > TRADE_MAX_OXEN;
        strcpy(message, OT_TRADE_GRASS);
        break;
    case CLOTHES:
        full = game->clothing + amount > MAX_CLOTHING;
        break;
    case BULLETS:
        full = game->bullets + amount > TRADE_MAX_BULLETS;
        break;
    case WHEELS:
        full = game->wheels + amount > MAX_PARTS;
        break;
    case AXLES:
        full = game->axles + amount > MAX_PARTS;
        break;
    case TONGUES:
        full = game->tongues + amount > MAX_PARTS;
        break;
    case FOOD:
        full = game->food + amount > MAX_FOOD;
        break;
    }
    return full;
}
