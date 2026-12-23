/* Retail editions total the surviving party and supplies before
   applying the leader's occupation bonus. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "game.h"
#include "legends.h"
#include "options.h"
#include "otalloc.h"
#include "screen.h"

enum { DONE_BUTTON = 1, NAME_FIELD = 2 };
enum { LABEL_X = 420, OPERATOR_X = 430, POINTS_X = 510 };

int FormatDate(struct Game *game, char *text);

int ShowScore(struct Game *game)
{
    /* Twice each multiplier, in occupation order, to allow half points. */
    int bonus[] = { 2, 4, 4, 2, 6, 3, 5, 7 };
    int i, score, points;
    int survivors = 0;
    int qualifies = 0;
    int rank;
    struct Dialog *panel;
    struct Legends *list;
    char line[80], value[20];
    struct Input input;
    char *occupations[] = { OT_OCCUPATIONS };

    list = AllocateMemory(sizeof(*list));
#ifdef CD
    if (!ReadLegends(list))
        DefaultLegends(list);
#else
    ReadLegends(list);
#endif
    for (i = 0; i < PARTY_SIZE; i++)
        if (game->condition[i] != DEAD)
            survivors++;

    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    txSetFont(fonts[2]);
    grDisplayMouse(grHIDE);
    grDrawRect(31, 31, 606, 447, grFILL);
    txSetAlign(txCENTER, txTOP);
    txPutString(OT_SCORE_TITLE, 320, 60);
    txSetAlign(txLEFT, txTOP);
    strcpy(line, OT_SCORE_ARRIVED);
    FormatDate(game, value);
    strcat(line, value);
    strcat(line, OT_SCORE_POINTS);
    txPutString(line, 70, 90);

    /* Each survivor earns 500 points in good health. Each worse health
       rating costs 100 points per person. */
    itoa(survivors, line, 10);
    if (survivors > 1)
        strcat(line, OT_SCORE_PEOPLE);
    else
        strcat(line, OT_SCORE_PERSON);
    strcat(line, OT_SCORE_ARRIVING);
    if (game->health / 35 < 1)
        strcat(line, OT_SCORE_GOOD);
    else if (game->health / 35 < 2)
        strcat(line, OT_SCORE_FAIR);
    else if (game->health / 35 < 3)
        strcat(line, OT_SCORE_POOR);
    else if (game->health / 35 < 4)
        strcat(line, OT_SCORE_VERY_POOR);
    strcat(line, OT_SCORE_HEALTH);
    itoa(500 - game->health / 35 * 100, value, 10);
    strcat(line, value);
    strcat(line, OT_SCORE_EQUALS);
    txSetAlign(txRIGHT, txTOP);
    txPutString(line, LABEL_X, 120);
    score = (500 - game->health / 35 * 100) * survivors;
    itoa(score, line, 10);
    txPutString(line, POINTS_X, 120);

    /* Print the calculation beside each contribution to the subtotal. */
    txPutString(OT_SCORE_WAGON, LABEL_X, 140);
    txPutString(OT_SCORE_WAGON_VALUE, POINTS_X, 140);
    score += 50;

    itoa(game->oxen, line, 10);
    strcat(line, OT_SCORE_OXEN);
    txPutString(line, LABEL_X, 160);
    score += game->oxen * 4;
    points = game->oxen * 4;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 160);

    points = game->wheels + game->tongues + game->axles;
    itoa(points, line, 10);
    strcat(line, OT_SCORE_PARTS);
    txPutString(line, LABEL_X, 180);
    score += points * 2;
    points = points * 2;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 180);

    itoa(game->clothing, line, 10);
    strcat(line, OT_SCORE_CLOTHES);
    txPutString(line, LABEL_X, 200);
    score += game->clothing * 2;
    points = game->clothing * 2;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 200);

    /* Award points only for complete groups of bullets, food and dollars. */
    itoa(game->bullets, line, 10);
    strcat(line, OT_SCORE_BULLETS);
    txPutString(line, LABEL_X, 220);
    score += game->bullets / 50;
    points = game->bullets / 50;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 220);

    itoa(game->food, line, 10);
    strcat(line, OT_SCORE_FOOD);
    txPutString(line, LABEL_X, 240);
    score += game->food / 25;
    points = game->food / 25;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 240);

    ltoa(game->money / 100, line, 10);
    strcat(line, OT_SCORE_MONEY);
    txPutString(line, OPERATOR_X, 260);
    score += game->money / 100 / 5;
    points = game->money / 100 / 5;
    itoa(points, line, 10);
    txPutString(line, POINTS_X, 260);
    grSetColor(colors[BLACK]);
    grDrawLine(425, 278, POINTS_X, 278);
    itoa(score, line, 10);
    txPutString(line, POINTS_X, 280);

    /* Display the half multipliers and round a half point up. */
    strcpy(line, occupations[game->occupation]);
    strcat(line, OT_SCORE_BONUS);
    txPutString(line, OPERATOR_X, 295);
    itoa(bonus[game->occupation] / 2, line, 10);
    if (game->occupation == TEACHER || game->occupation == SADDLEMAKER ||
        game->occupation == MERCHANT)
        strcat(line, OT_SCORE_HALF);
    txPutString(line, POINTS_X, 295);
#ifdef CD
    /* The CD widens the intermediate product. On diskette a large
       bonus can overflow a 16-bit integer before the division. */
    score = ((long)score * bonus[game->occupation] + 1) / 2;
#else
    score = (bonus[game->occupation] * score + 1) / 2;
#endif
    grDrawLine(425, 313, POINTS_X, 313);
    txPutString(OT_SCORE_TOTAL, LABEL_X, 315);
    itoa(score, line, 10);
    txPutString(line, POINTS_X, 315);
    grSetEventMask(PRESS_EVENTS);
    grDisplayMouse(grSHOW);

    /* Ties qualify. The name field starts with the party leader. */
    for (i = 0; i < list->count; i++)
        if (list->score[i] <= score)
            qualifies = 1;
    if (list->count < MAX_LEGENDS)
        qualifies = 1;
    i = -1;
    if (qualifies) {
        panel = LoadDialog("SCORE2.CTR");
        SetFieldText(NAME_FIELD, panel, game->name[0]);
        ShowDialog(panel);
        do {
            if (!grGetEvent(&input))
                i = DialogChoice(&input, panel);
            BlinkCursor(panel);
        } while (i != DONE_BUTTON);
    } else {
        panel = LoadDialog("SCORE1.CTR");
        RunDialog(panel);
    }

    if (qualifies) {
        /* Insert the new entry ahead of any earlier tie. */
        for (i = 0; i < list->count; i++)
            if (list->score[i] <= score)
                break;
        rank = i;
        strcpy(line, FieldText(NAME_FIELD, panel));
        if (strlen(line) < 1)
            strcpy(line, OT_SCORE_ANONYMOUS);

#ifdef CD
        /* The CD handles both appending and inserting with a single
           shift, dropping the last name if all ten slots are full. */
        if (list->count < MAX_LEGENDS)
            list->count++;
        if (list->count > rank) {
            for (i = list->count - 1; i > rank; i--) {
                list->score[i] = list->score[i - 1];
                strcpy(list->name[i], list->name[i - 1]);
            }
        }
        list->score[rank] = score;
        strcpy(list->name[rank], line);
#else
        if (list->count == rank) {
            rank = list->count;
            list->count++;
            strcpy(list->name[rank], line);
            list->score[rank] = score;
        } else {
            if (list->count < MAX_LEGENDS) {
                for (i = list->count; i > rank; i--) {
                    list->score[i] = list->score[i - 1];
                    strcpy(list->name[i], list->name[i - 1]);
                }
                list->count++;
            } else {
                for (i = MAX_LEGENDS - 1; i > rank; i--) {
                    list->score[i] = list->score[i - 1];
                    strcpy(list->name[i], list->name[i - 1]);
                }
            }
            list->score[rank] = score;
            strcpy(list->name[rank], line);
        }
#endif
        WriteLegends(list);
    }
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    FreeMemory(list);
    return 0;
}
