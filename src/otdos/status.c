/* Supplies and the health of the wagon party. Keep the small font
   available until the player closes the status panel. */
#include <string.h>
#include <stdlib.h>
#include <ottext.h>
#include "game.h"
#include "screen.h"

static struct Font statusFont;

int ShowStatus(struct Game *game)
{
    int length, shift, i, row;
    char text[56];
    char *conditions[] = { OT_CONDITIONS };
    char *occupations[] = { OT_OCCUPATIONS };
    char *ratings[] = { OT_HEALTH_RATINGS };

    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, brown, grOPAQUE);
    grDrawRect(116, 32, 377, 232, grFILL);
    txLibFont(imageMemory, &archive, "TINY.GFT", &statusFont);
    txSetFont(&statusFont);
    txSetColor(black, brown);
    txSetAlign(txCENTER, txTOP);
    txPutString("Status", 246, 36);
    txSetAlign(txLEFT, txTOP);
    txPutString("Current Supplies:", 138, 60);
    txPutString("Current Health:", 270, 60);

    /* Supply labels agree with the quantity, including zero. */
    txSetAlign(txLEFT, txTOP);
    strcpy(text, "ox");
    if (game->oxen != 1)
        strcat(text, "en");
    txPutString(text, 150, 80);
    strcpy(text, "set");
    if (game->clothing != 1)
        strcat(text, "s");
    strcat(text, " of clothes");
    txPutString(text, 150, 95);
    strcpy(text, "bullet");
    if (game->bullets != 1)
        strcat(text, "s");
    txPutString(text, 150, 110);
    strcpy(text, "wagon wheel");
    if (game->wheels != 1)
        strcat(text, "s");
    txPutString(text, 150, 125);
    strcpy(text, "wagon axle");
    if (game->axles != 1)
        strcat(text, "s");
    txPutString(text, 150, 140);
    strcpy(text, "wagon tongue");
    if (game->tongues != 1)
        strcat(text, "s");
    txPutString(text, 150, 155);
    strcpy(text, "pound");
    if (game->food != 1)
        strcat(text, "s");
    strcat(text, " of food");
    txPutString(text, 150, 170);

    /* Money is stored in cents. Move the digits and terminator from
       right to left, making room for the dollar sign and punctuation. */
    ltoa(game->money, text, 10);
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
    txPutString(text, 255, 200);
    txPutString(occupations[game->occupation], 255, 220);

    /* A named traveler without an illness uses the party's overall
       health rating. Each 35 points moves down one rating. */
    row = 0;
    for (i = 0; i < PARTY_SIZE; i++) {
        if (strlen(game->name[i])) {
            if (game->condition[i] != HEALTHY)
                txPutString(conditions[game->condition[i]], 320, 80 + row * 15);
            else
                txPutString(ratings[game->health / 35], 320, 80 + row * 15);
            txPutString(" - ", 301, 80 + row * 15);
            row++;
        }
    }

    /* Right-align the remaining columns. Skip empty names in both
       passes to keep each name beside the corresponding diagnosis. */
    txSetAlign(txRIGHT, txTOP);
    itoa(game->oxen, text, 10);
    txPutString(text, 145, 80);
    itoa(game->clothing, text, 10);
    txPutString(text, 145, 95);
    itoa(game->bullets, text, 10);
    txPutString(text, 145, 110);
    itoa(game->wheels, text, 10);
    txPutString(text, 145, 125);
    itoa(game->axles, text, 10);
    txPutString(text, 145, 140);
    itoa(game->tongues, text, 10);
    txPutString(text, 145, 155);
    itoa(game->food, text, 10);
    txPutString(text, 145, 170);
    txPutString("Money:", 245, 200);
    txPutString("Occupation:", 245, 220);
    row = 0;
    for (i = 0; i < PARTY_SIZE; i++) {
        if (strlen(game->name[i])) {
            txPutString(game->name[i], 300, 80 + row * 15);
            row++;
        }
    }
    grDisplayMouse(grSHOW);
    return 0;
}

int CloseStatus(void)
{
    return txFreeFont(&statusFont);
}
