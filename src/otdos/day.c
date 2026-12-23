/* Advance the travel clock, resolve the day's incidents and add them
   to the scrolling journal. The incident checks live in events.c. */
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "game.h"
#include "screen.h"
#include "sound.h"
#include "otalloc.h"

enum { JOURNAL_LIST = 99, JOURNAL_WIDTH = 240, LINE_LENGTH = 128 };
enum { DEATH_MUSIC = 17, WEATHER_WIDTH = 38 };
enum { MOURNING_COLOR = 4 };

int LandmarkMileage(int route, int landmark);
int PlayLandmarkMusic(int landmark);
int FormatDate(struct Game *game, char *text);
int ShowBreakdown(struct Game *game);
int PlayBreakdown(int part);
int AddLine(struct Dialog *panel, int number, char *text, int style);

int TravelDay(struct Game *game, struct Event *event, void *journal);
int ClearEvent(struct Event *event);
int SnowboundWagon(struct Game *game, struct Event *event);
int SnakeBite(struct Game *game, struct Event *event);
int FindFood(struct Game *game, struct Event *event);
int GatherFruit(struct Game *game, struct Event *event);
int SevereWeather(struct Game *game, struct Event *event);
int FogOrHail(struct Game *game, struct Event *event);
int LoseTrail(struct Game *game, struct Event *event);
int RoughTrail(struct Game *game, struct Event *event);
int Accident(struct Game *game, struct Event *event);
int LostOrFire(struct Game *game, struct Event *event);
int FindOrLoseSupplies(struct Game *game, struct Event *event);
int GrassAndWater(struct Game *game, struct Event *event);
int CheckIllness(struct Game *game, struct Event *event);

int NoSupplies(struct Event *event);
int ListSupplies(char *text, struct Event *event);
int ReportIllness(struct Game *game, struct Event *event, void *journal, char *text);
int ShowBurial(void);
int SeparateItems(char *text, int *started, int *remaining);
int WrapJournal(void *journal, char *text, int style);

int AdvanceDay(struct Game *game, long *lastDay, void *journal,
               int *mourning, struct GXImage *weather)
{
    struct Event event;
    int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int picture = 0;
    int normal = 0, warning = 2;
    int deaths = 0;
    int style, empty;
    char text[LINE_LENGTH];
    char *parts[] = { OT_EVENT_PARTS };

    /* The speed settings allow 8, 4 or 2 seconds per day. A deliberate
       rest still advances the calendar even when the wagon is stopped. */
    if (gxElapsedTime(*lastDay) >= (2 << (2 - settings.travelSpeed)) * 1000L) {
        if (game->stopped && !game->rest) {
            *lastDay = gxGetTime();
            return 0;
        }
        if (!game->rest && (!game->oxen || (game->oxen == 1 && game->sickOx))) {
            game->stopped = 1;
            *lastDay = gxGetTime();
            return 0;
        }

        game->day++;
        if (game->day > days[game->month]) {
            if (game->day != 29 || game->year % 4) {
                game->day = 1;
                game->month++;
                if (game->month > 11) {
                    game->month = 0;
                    game->year++;
                }
            }
        }

        /* Several independent events can happen on one travel day.
           Leave food, health and rest updates to TravelDay below. */
        if (!game->rest && !game->delay) {
            ClearEvent(&event);
            if (SnowboundWagon(game, &event))
                AddJournal(game, journal, OT_EVENT_SNOWBOUND, warning);

            ClearEvent(&event);
            if (SnakeBite(game, &event)) {
                strcpy(text, game->name[event.person]);
                strcat(text, OT_EVENT_SNAKE);
                AddJournal(game, journal, text, warning);
                if (event.kind == DEATH)
                    deaths = 1;
            }

            ClearEvent(&event);
            if (FindFood(game, &event))
                AddJournal(game, journal, OT_EVENT_FOOD, normal);
            ClearEvent(&event);
            if (GatherFruit(game, &event))
                AddJournal(game, journal, OT_EVENT_FRUIT, normal);

            ClearEvent(&event);
            if (SevereWeather(game, &event)) {
                if (event.kind == BLIZZARD_DELAY) {
                    picture = BLIZZARD;
                    strcpy(text, OT_EVENT_BLIZZARD);
                } else {
                    strcpy(text, OT_EVENT_STORM);
                    picture = STORM;
                }
                AddJournal(game, journal, text, warning);
            }

            ClearEvent(&event);
            if (FogOrHail(game, &event)) {
                if (event.kind == HEAVY_FOG)
                    strcpy(text, OT_EVENT_FOG);
                else {
                    picture = HAIL;
                    strcpy(text, OT_EVENT_HAIL);
                }
                AddJournal(game, journal, text, normal);
            }

            ClearEvent(&event);
            if (LoseTrail(game, &event)) {
                if (event.kind == LOST_TRAIL)
                    strcpy(text, OT_EVENT_LOST);
                else
                    strcpy(text, OT_EVENT_WRONG);
                AddJournal(game, journal, text, normal);
            }

            ClearEvent(&event);
            if (RoughTrail(game, &event)) {
                if (event.kind == IMPASSABLE)
                    strcpy(text, OT_EVENT_IMPASSABLE);
                else
                    strcpy(text, OT_EVENT_ROUGH);
                AddJournal(game, journal, text, warning);
            }

            /* A successful repair or replacement gets a regular journal
               entry. An unresolved breakdown also changes the wagon. */
            ClearEvent(&event);
            if (Accident(game, &event)) {
                style = warning;
                switch (event.kind) {
                case REPAIRED:
                    PlayBreakdown(event.detail);
                    strcpy(text, OT_EVENT_WAGON);
                    strcat(text, parts[event.detail]);
                    strcat(text, OT_EVENT_FIXED);
                    style = normal;
                    break;
                case REPLACED:
                    PlayBreakdown(event.detail);
                    strcpy(text, OT_EVENT_WAGON);
                    strcat(text, parts[event.detail]);
                    strcat(text, OT_EVENT_REPLACED);
                    style = normal;
                    break;
                case STRANDED:
                    PlayBreakdown(event.detail);
                    ShowBreakdown(game);
                    strcpy(text, OT_EVENT_BROKEN);
                    strcat(text, parts[event.detail]);
                    strcat(text, OT_EVENT_STRANDED);
                    break;
                case NO_OXEN:
                    ShowBreakdown(game);
                    strcpy(text, OT_EVENT_NO_OXEN);
                    break;
                case SICK_OX:
                    strcpy(text, OT_EVENT_SICK_OX);
                    break;
                case DEAD_OX:
                    ShowBreakdown(game);
                    strcpy(text, OT_EVENT_DEAD_OX);
                    break;
                case ARM_INJURY:
                    strcpy(text, game->name[event.person]);
                    strcat(text, OT_EVENT_ARM);
                    break;
                case LEG_INJURY:
                    strcpy(text, game->name[event.person]);
                    strcat(text, OT_EVENT_LEG);
                    break;
                default:
                    /* The farmer saving an ox also reaches this fallback. */
                    strcpy(text, OT_EVENT_WIND);
                }
                AddJournal(game, journal, text, style);
                if (event.kind == DEATH)
                    deaths = 1;
            }

            ClearEvent(&event);
            if (LostOrFire(game, &event)) {
                style = normal;
                switch (event.kind) {
                case WANDERING_OX:
                    strcpy(text, OT_EVENT_OX_LOST);
                    AddJournal(game, journal, text, style);
                    break;
                case LOST_TRAVELER:
                    strcpy(text, game->name[event.person]);
                    strcat(text, OT_EVENT_MISSING);
                    AddJournal(game, journal, text, style);
                    break;
                case WAGON_FIRE:
                    if (!NoSupplies(&event)) {
                        strcpy(text, OT_EVENT_FIRE);
                        ListSupplies(text, &event);
                        strcat(text, ".");
                        AddJournal(game, journal, text, warning);
                    }
                    break;
                default:
                    strcpy(text, OT_EVENT_WIND);
                }
            }

            /* An empty abandoned wagon is news. A theft that took
               nothing has no journal entry. */
            ClearEvent(&event);
            if (FindOrLoseSupplies(game, &event)) {
                empty = NoSupplies(&event);
                style = normal;
                if (event.kind == ABANDONED_WAGON) {
                    if (empty) {
                        strcpy(text, OT_EVENT_EMPTY_WAGON);
                        strcat(text, OT_EVENT_EMPTY_END);
                    } else {
                        strcpy(text, OT_EVENT_FOUND);
                        ListSupplies(text, &event);
                        strcat(text, OT_EVENT_ABANDONED);
                    }
                    AddJournal(game, journal, text, style);
                } else if (!empty) {
                    strcpy(text, OT_EVENT_STOLEN);
                    ListSupplies(text, &event);
                    strcat(text, OT_EVENT_THEFT_END);
                    AddJournal(game, journal, text, warning);
                }
            }

            ClearEvent(&event);
            if (GrassAndWater(game, &event)) {
                switch (event.kind) {
                case NO_GRASS:
                    strcpy(text, OT_EVENT_NO_GRASS);
                    break;
                case BAD_WATER:
                    strcpy(text, OT_EVENT_BAD_WATER);
                    break;
                case NO_WATER:
                    strcpy(text, OT_EVENT_NO_WATER);
                    break;
                default:
                    strcpy(text, OT_EVENT_WIND);
                }
                AddJournal(game, journal, text, normal);
            }

            ClearEvent(&event);
            if (CheckIllness(game, &event))
                deaths = ReportIllness(game, &event, journal, text);
        }

        ClearEvent(&event);
        if (TravelDay(game, &event, journal))
            deaths += ReportIllness(game, &event, journal, text);
        if (deaths && game->condition[0] != DEAD) {
            ShowBurial();
            PlayLandmarkMusic(DEATH_MUSIC);
            *mourning = 1;
            game->stopped = 1;
        }

        /* Stop exactly at the next landmark. A severe weather picture
           takes precedence over the ordinary daily forecast. */
        if (game->distance >= LandmarkMileage(game->route, game->landmark))
            game->distance = LandmarkMileage(game->route, game->landmark);
        if (!picture)
            picture = game->weather;
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(weather, picture * WEATHER_WIDTH, 0,
                       400, 100, 438, 147, gxSET);
        grDisplayMouse(grSHOW);
        *lastDay = gxGetTime();
        return 1;
    }
    return 0;
}

/* Count kinds of supplies first so the last item can take a conjunction.
   The display order differs from the order in the saved game. */
int ListSupplies(char *text, struct Event *event)
{
    char number[10];
    int started = 0, remaining = 0;
    int length, shift, i;
    int decimal, thousands;

    if (event->food)
        remaining++;
    if (event->wheels)
        remaining++;
    if (event->axles)
        remaining++;
    if (event->tongues)
        remaining++;
    if (event->bullets)
        remaining++;
    if (event->clothing)
        remaining++;
    if (event->oxen)
        remaining++;
    if (event->money)
        remaining++;
    remaining--;

    if (event->oxen) {
        SeparateItems(text, &started, &remaining);
        itoa(event->oxen, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_OX);
        if (event->oxen > 1)
            strcat(text, OT_EVENT_OX_PLURAL);
    }
    if (event->clothing) {
        SeparateItems(text, &started, &remaining);
        itoa(event->clothing, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_SET);
        if (event->clothing > 1)
            strcat(text, "s");
        strcat(text, OT_EVENT_CLOTHING);
    }
    if (event->bullets) {
        SeparateItems(text, &started, &remaining);
        itoa(event->bullets, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_BULLET);
        if (event->bullets > 1)
            strcat(text, "s");
    }
    if (event->wheels) {
        SeparateItems(text, &started, &remaining);
        itoa(event->wheels, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_WHEEL);
        if (event->wheels > 1)
            strcat(text, "s");
    }
    if (event->axles) {
        SeparateItems(text, &started, &remaining);
        itoa(event->axles, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_AXLE);
        if (event->axles > 1)
            strcat(text, "s");
    }
    if (event->tongues) {
        SeparateItems(text, &started, &remaining);
        itoa(event->tongues, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_TONGUE);
        if (event->tongues > 1)
            strcat(text, "s");
    }
    if (event->food) {
        SeparateItems(text, &started, &remaining);
        itoa(event->food, number, 10);
        strcat(text, number);
        strcat(text, OT_EVENT_POUND);
        if (event->food > 1)
            strcat(text, "s");
        strcat(text, OT_EVENT_OF_FOOD);
    }

    /* Convert cents in place, moving the terminator and digits right
       to leave room for the dollar sign and punctuation. */
    if (event->money) {
        SeparateItems(text, &started, &remaining);
        ltoa(event->money, number, 10);
        length = strlen(number);
        if (length == 1) {
            number[4] = number[1];
            number[3] = number[0];
            number[2] = '0';
            number[1] = '.';
        } else {
            shift = 2 + (length > 5);
            i = length;
            decimal = length - 2;
            thousands = length - 5;
            while (i > -1) {
                number[i + shift] = number[i];
                if (decimal == i) {
                    shift--;
                    number[i + shift] = '.';
                }
                if (length > 5 && thousands == i) {
                    shift--;
                    number[i + shift] = ',';
                }
                i--;
            }
        }
        number[0] = '$';
        strcat(text, number);
    }
    return 0;
}

/* remaining counts the items after this one. Put the conjunction
   before the last item, except when the list has just one entry. */
int SeparateItems(char *text, int *started, int *remaining)
{
    if (*started) {
        strcat(text, ", ");
        if (!*remaining)
            strcat(text, OT_EVENT_AND);
    }
    (*remaining)--;
    *started = 1;
    return 0;
}

/* Skip the list of goods when the incident changed no supplies. */
int NoSupplies(struct Event *event)
{
    int count = 0;

    count += event->food ? 1 : 0;
    count += event->wheels ? 1 : 0;
    count += event->axles ? 1 : 0;
    count += event->tongues ? 1 : 0;
    count += event->bullets ? 1 : 0;
    count += event->clothing ? 1 : 0;
    count += event->oxen ? 1 : 0;
    count += event->money ? 1 : 0;
    if (count)
        return 0;
    return 1;
}

/* Play the alert once per incident. Print the date only before the
   first entry for that day, then split long messages at a space. */
int AddJournal(struct Game *game, void *journal, char *text, int style)
{
    int split, i, j;
    char line[LINE_LENGTH];

    txSetFont(fonts[1]);
    if (style && CheckIn()) {
        StopSound();
        if (soundEnabled)
            DigPlay2(&beep);
    }
    if (game->day != journalDay) {
        FormatDate(game, line);
        AddLine(journal, JOURNAL_LIST, line, 0);
        journalDay = game->day;
    }
    if (strlen(text) > LINE_LENGTH - 1) {
        split = LINE_LENGTH - 1;
        while (text[split] != ' ')
            split--;
        j = 0;
        for (i = split; text[i]; i++)
            line[j++] = text[i];
        text[split] = 0;
        line[j] = 0;
        WrapJournal(journal, text, style);
        WrapJournal(journal, line, style);
    } else
        WrapJournal(journal, text, style);
    return 0;
}

/* The journal uses a proportional font. Trim one word at a time until
   the line fits, keeping the leading space on the continuation. */
int WrapJournal(void *journal, char *text, int style)
{
    int i;
    char line[LINE_LENGTH];

    while (txStrWidth(text) > JOURNAL_WIDTH) {
        strcpy(line, text);
        while (txStrWidth(line) > JOURNAL_WIDTH) {
            i = strlen(line);
            while (line[i] != ' ')
                i--;
            line[i] = 0;
        }
        AddLine(journal, JOURNAL_LIST, line, style);
        text += i;
    }
    AddLine(journal, JOURNAL_LIST, text, style);
    return 0;
}

/* Illness messages use the current condition. Once the traveler has
   died the event records the previous condition instead. */
int ReportIllness(struct Game *game, struct Event *event, void *journal, char *text)
{
    int style = 2;
    int normal = 0;
    int died = 0;
    char *illness[] = { OT_ILLNESS_LINES };
    char *death[] = { OT_DEATH_LINES };

    strcpy(text, game->name[event->person]);
    switch (event->kind) {
    case RECOVERED:
        strcat(text, OT_RECOVERED);
        style = normal;
        break;
    case DEATH:
        /* All three editions test exhaustion twice here. */
        if (event->detail == EXHAUSTION || event->detail == FEVER ||
            event->detail == EXHAUSTION || event->detail == BROKEN_ARM ||
            event->detail == BROKEN_LEG)
            strcat(text, OT_EVENT_DIED);
        else
            strcat(text, death[event->detail]);
        died = 1;
        break;
    case NEW_ILLNESS:
        strcat(text, illness[game->condition[event->person]]);
        break;
    }
    AddJournal(game, journal, text, style);
    return died;
}

/* Draw the mourning panel over the landscape, with a colored rule
   separating the picture and the caption. */
int ShowBurial(void)
{
    struct GXImage *image;

    txSetFont(fonts[2]);
    LoadImage(&image, "DEATH.PCC");
    grDisplayMouse(grHIDE);
    gxPutImage(image, 0, 116, 32, gxSET);
    grSetColor(colors[BLACK]);
    grDrawLine(116, 187, 377, 187);
    grDrawLine(116, 189, 377, 189);
    grSetColor(colors[MOURNING_COLOR]);
    grDrawLine(116, 188, 377, 188);
    grSetFillStyle(grFSOLID, colors[BROWN], grOPAQUE);
    grDrawRect(116, 190, 377, 232, grFILL);
    txSetAlign(txCENTER, txTOP);
    txSetColor(colors[BLACK], colors[BROWN]);
    txPutString(OT_EVENT_MOURNING, 246, 205);
    grDisplayMouse(grSHOW);
    gxDestroyVirtual(image);
    FreeMemory(image);
    return 0;
}
