/* Daily weather, health and incidents on the trail. */

#include <string.h>
#include <ottext.h>
#include "game.h"
#include "genus.h"

int TravelDay(struct Game *game, struct Event *event, void *journal);
int Temperature(struct Game *game);
int Precipitation(struct Game *game);
int CheckIllness(struct Game *game, struct Event *event);

/* Both resting and unexpected delays count down before the wagon moves.
   The return value tells the caller whether it must report an illness. */
int TravelDay(struct Game *game, struct Event *event, void *journal)
{
    long miles = 0;
    int sick, dead, team, exposure, fatigue;
    long snowFactor;
    int strength, i;
    int report = 0;
    long rain, snow;
    int hunger, temperatureStress;
    char text[50];

    if (game->delay > 0)
        game->delay--;
    if (game->rest > 0)
        game->rest--;

    /* A storm adds water or snow even when it clears the next day.
       A fresh precipitation roll replaces the corresponding amount. */
    rain = 0;
    snow = 0;
    switch (game->weather) {
    case STORM:
        rain = 100;
        break;
    case BLIZZARD:
        snow = 800;
        break;
    case HAIL:
        rain = 50;
        break;
    }
    if (game->weather == STORM || game->weather == HAIL || game->weather == BLIZZARD || gxGetRandom(2)) {
        game->weather = gxGetRandom(3);
        game->temperature = Temperature(game);
        if (Precipitation(game)) {
            if (game->temperature <= 1) {
                if (gxGetRandom(10) < 3) {
                    game->weather = VERY_SNOWY;
                    snow = 640;
                } else {
                    game->weather = SNOWY;
                    snow = 160;
                }
            } else {
                if (gxGetRandom(10) < 3) {
                    game->weather = VERY_RAINY;
                    rain = 80;
                } else {
                    game->weather = RAINY;
                    rain = 20;
                }
            }
        }
    }
    game->rain = game->rain * 9 / 10 + rain;
    game->snow = game->snow * 97 / 100 + snow;
    if (game->snow > 0 && (game->temperature >= 3 || game->weather == VERY_RAINY)) {
        game->rain += 50;
        if (game->snow < 500)
            game->snow = 0;
        else
            game->snow -= 500;
    }

    /* Weather still wears the party down on days off. A sick ox
       cannot pull, even if the team still has enough oxen to travel. */
    if (!game->delay && !game->rest)
        fatigue = game->pace * 2 + 2;
    else
        fatigue = 0;
    if (game->weather >= RAINY) {
        fatigue++;
        if (game->weather >= SNOWY)
            fatigue++;
    }
    team = game->oxen;
    if (game->sickOx)
        team--;
    sick = 0;
    dead = 0;
    if (game->health > 139)
        game->health = 139;
    for (i = 0; i < PARTY_SIZE; i++) {
        if (game->condition[i] == DEAD)
            dead++;
        if (game->condition[i] != HEALTHY && game->condition[i] != DEAD) {
            sick++;
            if (--game->recovery[i] == 0) {
                game->condition[i] = HEALTHY;
                strcpy(text, game->name[i]);
                strcat(text, OT_RECOVERED);
                AddJournal(game, journal, text, 0);
            }
        }
    }

    /* The two middle temperature bands cost nothing. Spare clothes
       help against cold only in complete sets for the whole party.
       As elsewhere on the trail, at least one traveler must be alive. */
    if (game->temperature < 3)
        temperatureStress = 2 - game->temperature;
    else
        temperatureStress = game->temperature - 3;
    if (PARTY_SIZE - dead > 0)
        exposure = 5 - game->temperature * 2 - game->clothing / (PARTY_SIZE - dead);
    if (exposure < 0)
        exposure = 0;
    if (game->food > 0)
        hunger = game->rations * 2;
    else
        hunger = 16;
    game->hardship = (game->hardship - 1) / 2;
    if (exposure > 0 || !game->food)
        game->hardship++;
    game->health = game->health * 9 / 10 + temperatureStress + exposure + hunger + fatigue + game->hardship + sick + game->healthPenalty;
    game->food -= (3 - game->rations) * (PARTY_SIZE - dead);
    if (game->food < 0)
        game->food = 0;
    if (game->health > 139) {
        if (game->condition[0] != DEAD)
            report = CheckIllness(game, event);
        game->health = 139;
    }
    game->healthPenalty = 0;

    /* Four healthy oxen give full speed. Deep snow can stop travel
       entirely. At Fort Laramie the base speed drops to 12. */
    if (!game->delay && !game->rest && !game->stopped) {
        int normalMiles;

        snowFactor = 4000 - game->snow;
        if (snowFactor < 0)
            snowFactor = 0;
        if (team > 4)
            team = 4;
        strength = 10 - sick;
        if (game->landmark < FORT_LARAMIE)
            normalMiles = 20;
        else
            normalMiles = 12;
        /* Four oxen, two pace units, ten health points and clear ground. */
        miles = team * normalMiles * (game->pace + 2) * strength * snowFactor / 320000L;
        game->distance += miles;
    }
    return report;
}

/* The six regions share the same boundaries in both climate tables.
   Columns run from January through December. */
int Temperature(struct Game *game)
{
    int region, temperature;
    int average[6][12] = {
        { 19, 23, 33, 46, 55, 65, 70, 68, 60, 49, 35, 24 },
        { 13, 18, 26, 39, 49, 59, 65, 63, 53, 41, 27, 17 },
        { 13, 17, 22, 32, 42, 52, 61, 59, 48, 37, 23, 16 },
        { 10, 14, 22, 33, 42, 51, 59, 57, 47, 36, 21, 11 },
        { 20, 26, 32, 40, 48, 55, 64, 62, 53, 42, 30, 22 },
        { 28, 33, 36, 41, 47, 51, 56, 56, 53, 44, 36, 31 }
    };

    if (game->landmark < 2)
        region = 0;
    else if (game->landmark < 4)
        region = 1;
    else if (game->landmark < 6)
        region = 2;
    else if (game->landmark < 10)
        region = 3;
    else if (game->landmark < 13)
        region = 4;
    else
        region = 5;
    temperature = (average[region][game->month] + gxGetRandom(41)) / 20;
    return temperature;
}

/* Each entry is the threshold for a roll on a scale of 1,000.
   TravelDay uses the temperature to decide whether to add snow or rain. */
int Precipitation(struct Game *game)
{
    int region, wet;
    int chance[6][12] = {
        {  39,  42,  78, 99, 144, 144, 117, 120, 126, 90,  57,  45 },
        {  15,  15,  30, 63,  90,  99,  81,  66,  48, 30,  15,  15 },
        {  15,  15,  27, 48,  63,  39,  30,  18,  27, 27,  21,  15 },
        {  15,  21,  36, 69,  75,  39,  24,  15,  33, 42,  24,  18 },
        {  45,  39,  39, 36,  36,  27,   9,   9,  18, 30,  39,  42 },
        { 171, 123, 108, 69,  63,  48,  15,  30,  51, 99, 162, 192 }
    };

    if (game->landmark < 2)
        region = 0;
    else if (game->landmark < 4)
        region = 1;
    else if (game->landmark < 6)
        region = 2;
    else if (game->landmark < 10)
        region = 3;
    else if (game->landmark < 13)
        region = 4;
    else
        region = 5;
    wet = gxGetRandom(1000) < chance[region][game->month];
    return wet;
}

/* Injuries pick a companion, trying again for an empty or dead slot.
   After 1,000 draws the leader takes the incident. */
int PickMember(struct Game *game)
{
    int tries = 1000, member;

    do {
        member = gxGetRandom(PARTY_SIZE - 1) + 1;
        tries--;
    } while (game->condition[member] == DEAD && tries);
    if (!tries)
        member = 0;
    return member;
}

/* A delay is counted down on the morning of the next travel day. */
int DelayTravel(int days, struct Game *game)
{
    if (game->delay < days)
        game->delay = days + 1;
    return 0;
}

/* Clear the previous incident before filling in a new journal entry. */
int ClearEvent(struct Event *event)
{
    event->kind = 0;
    event->person = 0;
    event->detail = 0;
    event->food = 0;
    event->wheels = 0;
    event->axles = 0;
    event->tongues = 0;
    event->bullets = 0;
    event->money = 0;
    event->oxen = 0;
    event->clothing = 0;
    return 0;
}

/* Deep snow can force a delay even on a day with no fresh snowfall. */
int SnowboundWagon(struct Game *game, struct Event *event)
{
    if (game->snow >= 3000) {
        DelayTravel(gxGetRandom(10) + 1, game);
        event->kind = SNOWBOUND;
        return 1;
    }
    return 0;
}

/* Only warmer days qualify. Temperature is a category, not degrees.
   A bite can extend a traveler's recovery but never shortens it. */
int SnakeBite(struct Game *game, struct Event *event)
{
    int member, days;

    if (game->temperature >= 3 && gxGetRandom(100) < 4) {
        member = PickMember(game);
        game->condition[member] = SNAKEBITE;
        days = gxGetRandom(3) + 9;
        if (game->recovery[member] < days)
            game->recovery[member] = days;
        event->kind = BITTEN;
        event->person = member;
        return 1;
    }
    return 0;
}

/* This emergency supply is available only when the wagon is out of food. */
int FindFood(struct Game *game, struct Event *event)
{
    if (!game->food && gxGetRandom(100) < 5) {
        game->food += 30;
        if (game->food > MAX_FOOD)
            game->food = MAX_FOOD;
        event->kind = FOUND_FOOD;
        event->food = 30;
        return 1;
    }
    return 0;
}

int GatherFruit(struct Game *game, struct Event *event)
{
    /* The journal reports all 20 pounds even near the wagon limit. */
    if (game->month >= 4 && game->month <= 8 && gxGetRandom(100) < 4) {
        game->food += 20;
        if (game->food > MAX_FOOD)
            game->food = MAX_FOOD;
        event->kind = WILD_FRUIT;
        event->food = 20;
        return 1;
    }
    return 0;
}

int SevereWeather(struct Game *game, struct Event *event)
{
    /* The original tests both weather thresholds. VERY_RAINY
       already covers the higher values, including VERY_SNOWY. */
    if ((game->weather >= VERY_RAINY || game->weather >= VERY_SNOWY || game->temperature <= 1) && gxGetRandom(100) < 15) {
        if (game->temperature <= 1) {
            DelayTravel(1, game);
            game->weather = BLIZZARD;
            event->kind = BLIZZARD_DELAY;
            return 1;
        }
        if (game->temperature >= 4) {
            DelayTravel(1, game);
            game->weather = STORM;
            event->kind = STORM_DELAY;
            return 1;
        }
    }
    return 0;
}

/* Fog delays travel west of Fort Hall. Hail changes the weather on
   the earlier part of the route without imposing a delay here. */
int FogOrHail(struct Game *game, struct Event *event)
{
    if (gxGetRandom(100) < 6) {
        if (game->landmark > FORT_HALL && game->temperature < 5) {
            DelayTravel(1, game);
            event->kind = HEAVY_FOG;
            return 1;
        }
        if (game->landmark <= FORT_HALL && game->temperature == 5) {
            game->weather = HAIL;
            event->kind = HAILSTORM;
            return 1;
        }
    }
    return 0;
}

/* Both messages describe the same delay. Choose the wording last. */
int LoseTrail(struct Game *game, struct Event *event)
{
    if (gxGetRandom(100) < 2) {
        DelayTravel(gxGetRandom(5) + 1, game);
        if (gxGetRandom(2)) {
            event->kind = LOST_TRAIL;
            return 1;
        } else {
            event->kind = WRONG_TRAIL;
            return 1;
        }
    }
    return 0;
}

/* Beyond Fort Hall, bad ground can cost travel time or party health. */
int RoughTrail(struct Game *game, struct Event *event)
{
    if (game->landmark > FORT_HALL && gxGetRandom(100) < 5) {
        if (gxGetRandom(2)) {
            DelayTravel(gxGetRandom(10) + 1, game);
            event->kind = IMPASSABLE;
            return 1;
        } else {
            game->healthPenalty = 10;
            event->kind = ROUGH_TRAIL;
            return 1;
        }
    }
    return 0;
}

/* A blacksmith or carpenter gets a second chance to repair the part.
   A failed repair consumes a spare or stops the wagon until a trade. */
int BreakPart(struct Game *game, struct Event *event)
{
    int part = gxGetRandom(3);

    event->detail = part;
    if (gxGetRandom(2))
        return REPAIRED;
    if (game->occupation == BLACKSMITH && gxGetRandom(2))
        return REPAIRED;
    if (game->occupation == CARPENTER && gxGetRandom(2))
        return REPAIRED;
    switch (part) {
    case WHEEL:
        if (game->wheels > 0) {
            game->wheels--;
            return REPLACED;
        }
        game->stopped = 1;
        game->brokenPart = WHEEL + 1;
        return STRANDED;
    case AXLE:
        if (game->axles > 0) {
            game->axles--;
            return REPLACED;
        }
        game->stopped = 1;
        game->brokenPart = AXLE + 1;
        return STRANDED;
    case TONGUE:
        if (game->tongues > 0) {
            game->tongues--;
            return REPLACED;
        }
        game->stopped = 1;
        game->brokenPart = TONGUE + 1;
        return STRANDED;
    }
    return REPAIRED;
}

/* Only one ox can be sick. A second bout kills that ox. */
int SickOx(struct Game *game)
{
    if (!game->oxen)
        return NO_OXEN;
    if (game->occupation == FARMER && gxGetRandom(2))
        return FARMER_SAVED_OX;
    if (game->sickOx) {
        game->oxen--;
        game->sickOx = 0;
        return DEAD_OX;
    } else {
        game->sickOx = 1;
        return SICK_OX;
    }
    /* Both branches return. Borland still emits this fallback in all
       three games, immediately after the second return. */
    return SICK_OX;
}

/* A fracture starts a new recovery period unless the traveler
   already has more days of recovery left. */
int Fracture(struct Game *game, struct Event *event)
{
    int member = PickMember(game);
    int days;

    if (gxGetRandom(2)) {
        game->condition[member] = BROKEN_ARM;
        days = gxGetRandom(5) + 28;
        if (game->recovery[member] < days)
            game->recovery[member] = days;
        event->person = member;
        return ARM_INJURY;
    } else {
        game->condition[member] = BROKEN_LEG;
        days = gxGetRandom(5) + 28;
        if (game->recovery[member] < days)
            game->recovery[member] = days;
        event->person = member;
        return LEG_INJURY;
    }
    /* Accident checks for this failure result. As in SickOx, both
       branches above already return, so the check never succeeds. */
    return -1;
}

/* The chance of an accident rises after Fort Hall. Roll for the
   damage only when the initial check has succeeded. */
int Accident(struct Game *game, struct Event *event)
{
    int choice;

    if ((game->landmark <= FORT_HALL && gxGetRandom(100) < 4) || (game->landmark > FORT_HALL && gxGetRandom(100) < 7)) {
        choice = gxGetRandom(3);
        switch (choice) {
        case 0:
            event->kind = BreakPart(game, event);
            return 1;
        case 1:
            event->kind = SickOx(game);
            return 1;
        case 2:
            event->kind = Fracture(game, event);
            if (event->kind == -1)
                return 0;
            return 1;
        }
        return 0;
    }
    return 0;
}

/* The first two incidents delay travel. A wagon fire checks each
   kind of cargo separately and can leave everything untouched. */
int LostOrFire(struct Game *game, struct Event *event)
{
    int choice;

    if (gxGetRandom(100) < 1) {
        choice = gxGetRandom(3);
        switch (choice) {
        case 0:
            DelayTravel(gxGetRandom(3) + 1, game);
            event->kind = WANDERING_OX;
            return 1;
        case 1:
            event->person = PickMember(game);
            DelayTravel(gxGetRandom(5) + 1, game);
            event->kind = LOST_TRAVELER;
            return 1;
        case 2:
            if (gxGetRandom(2)) {
                event->food = gxGetRandom(game->food);
                game->food -= event->food;
            }
            if (gxGetRandom(2)) {
                event->wheels = gxGetRandom(game->wheels);
                game->wheels -= event->wheels;
            }
            if (gxGetRandom(2)) {
                event->axles = gxGetRandom(game->axles);
                game->axles -= event->axles;
            }
            if (gxGetRandom(2)) {
                event->tongues = gxGetRandom(game->tongues);
                game->tongues -= event->tongues;
            }
            if (gxGetRandom(2)) {
                event->bullets = gxGetRandom(game->bullets);
                game->bullets -= event->bullets;
            }
            if (gxGetRandom(2)) {
                event->clothing = gxGetRandom(game->clothing);
                game->clothing -= event->clothing;
            }
            event->kind = WAGON_FIRE;
            return 1;
        }
        return 0;
    }
    return 0;
}

/* Scavenged supplies are recorded before applying the carrying limits.
   A thief tries just one type of cargo, taking money if it is absent. */
int FindOrLoseSupplies(struct Game *game, struct Event *event)
{
    int supply, available, taken;

    if (gxGetRandom(100) < 1) {
        if (gxGetRandom(2)) {
            if (gxGetRandom(2)) {
                event->wheels = gxGetRandom(3) + 1;
                game->wheels += event->wheels;
                if (game->wheels > MAX_PARTS)
                    game->wheels = MAX_PARTS;
            }
            if (gxGetRandom(2)) {
                event->axles = gxGetRandom(3) + 1;
                game->axles += event->axles;
                if (game->axles > MAX_PARTS)
                    game->axles = MAX_PARTS;
            }
            if (gxGetRandom(2)) {
                event->tongues = gxGetRandom(3) + 1;
                game->tongues += event->tongues;
                if (game->tongues > MAX_PARTS)
                    game->tongues = MAX_PARTS;
            }
            if (gxGetRandom(2)) {
                event->bullets = gxGetRandom(40) + 20;
                game->bullets += event->bullets;
                if (game->bullets > MAX_BULLETS)
                    game->bullets = MAX_BULLETS;
            }
            if (gxGetRandom(2)) {
                event->clothing = gxGetRandom(3) + 1;
                game->clothing += event->clothing;
                if (game->clothing > MAX_CLOTHING)
                    game->clothing = MAX_CLOTHING;
            }
            event->kind = ABANDONED_WAGON;
            return 1;
        } else {
            supply = gxGetRandom(4);
            switch (supply) {
            case 0:
                available = game->oxen;
                break;
            case 1:
                available = game->clothing;
                break;
            case 2:
                available = game->bullets;
                break;
            case 3:
                available = game->food;
                break;
            }
            if (available > 0) {
                if (available > 100)
                    taken = gxGetRandom(100) + 1;
                else
                    taken = gxGetRandom(available) + 1;
                switch (supply) {
                case 0:
                    event->oxen = taken;
                    game->oxen -= taken;
                    if (gxGetRandom(100) < 25)
                        game->sickOx = 0;
                    event->kind = STOLEN_OXEN;
                    return 1;
                case 1:
                    event->clothing = taken;
                    game->clothing -= taken;
                    event->kind = STOLEN_CLOTHING;
                    return 1;
                case 2:
                    event->bullets = taken;
                    game->bullets -= taken;
                    event->kind = STOLEN_BULLETS;
                    return 1;
                case 3:
                    event->food = taken;
                    game->food -= taken;
                    event->kind = STOLEN_FOOD;
                    return 1;
                }
            } else {
                /* The thief takes whole dollars, leaving the cents.
                   A purse with one dollar or less loses nothing. */
                if (game->money > 100) {
                    if (game->money > 10000) {
                        event->money = (gxGetRandom(100) + 1) * 100L;
                        game->money -= event->money;
                    } else {
                        taken = game->money / 100;
                        event->money = (gxGetRandom(taken) + 1) * 100L;
                        game->money -= event->money;
                    }
                }
                event->kind = STOLEN_MONEY;
                return 1;
            }
        }
    }
    return 0;
}

/* Dry country can lack grazing. Snow still supplies drinking water. */
int GrassAndWater(struct Game *game, struct Event *event)
{
    int choice;

    if (!game->rain && gxGetRandom(2)) {
        choice = gxGetRandom(100);
        if (choice < 40) {
            event->kind = NO_GRASS;
            return 1;
        }
        if (!game->snow) {
            if (choice < 60) {
                game->healthPenalty = 20;
                event->kind = BAD_WATER;
                return 1;
            }
            game->healthPenalty = 10;
            event->kind = NO_WATER;
            return 1;
        }
    }
    return 0;
}

int Illness(struct Game *game, struct Event *event);

/* Each additional 15 points of poor health raises the illness threshold. */
int CheckIllness(struct Game *game, struct Event *event)
{
    if (gxGetRandom(60) < game->health / 15 + 1) {
        Illness(game, event);
        return 1;
    }
    return 0;
}

/* A healthy traveler gets sick. A second illness or injury is fatal
   unless a doctor intervenes. The doctor has better odds for a fracture. */
int Illness(struct Game *game, struct Event *event)
{
    int member, condition, disease;

    member = PickMember(game);
    event->person = member;
    condition = game->condition[member];
    game->healthPenalty = 20;
    if (condition != HEALTHY) {
        if (game->occupation == DOCTOR) {
            if (!gxGetRandom(condition == BROKEN_LEG || condition == BROKEN_ARM ? 2 : 3))
                event->kind = DOCTOR_SAVED;
            else {
                if (game->health > 105)
                    game->health = 105;
                event->detail = game->condition[member];
                game->condition[member] = DEAD;
                event->kind = DEATH;
            }
        } else {
            if (game->health > 105)
                game->health = 105;
            event->detail = game->condition[member];
            game->condition[member] = DEAD;
            event->kind = DEATH;
        }
    } else {
        disease = gxGetRandom(6);
        game->condition[member] = disease;
        game->recovery[member] = gxGetRandom(3) + 9;
        event->kind = NEW_ILLNESS;
    }
    return 0;
}
