#ifndef GAME_H
#define GAME_H

#include "genus.h"

enum { PARTY_SIZE = 5, NAME_LENGTH = 15 };
enum { BANKER, BLACKSMITH, CARPENTER, DOCTOR, FARMER, MERCHANT, SADDLEMAKER, TEACHER };
enum { EXHAUSTION, TYPHOID, CHOLERA, MEASLES, DYSENTERY, FEVER, BROKEN_LEG, BROKEN_ARM, SNAKEBITE, HEALTHY, DEAD };
enum { SUNNY, PARTLY_CLOUDY, CLOUDY, RAINY, VERY_RAINY, SNOWY, VERY_SNOWY, STORM, BLIZZARD, HAIL };
enum { WHEEL, AXLE, TONGUE };
enum { MAX_FOOD = 2000, MAX_PARTS = 3, MAX_BULLETS = 1800, MAX_CLOTHING = 50 };
enum { FORT_LARAMIE = 5, FORT_HALL = 11 };
enum { KANSAS_RIVER = 1, BIG_BLUE_RIVER = 2, GREEN_RIVER = 9, SNAKE_RIVER = 12 };
enum { SOUTH_PASS = 7, GRANDE_RONDE = 14, THE_DALLES = 16 };
enum { BOTH_FORTS, SKIP_BRIDGER, SKIP_WALLA_WALLA, SKIP_BOTH };
enum { FORD, CAULK, FERRY, HIRE_GUIDE };

/* The travel loop resets these when a journey starts. The journal
   remembers the last date printed and the trader remembers the item. */
extern int journalDay;
extern int tradeSelection;

/* The leader travels in slot zero. A traveler with an empty name also
   counts as DEAD, so a smaller party uses the same five slots. */
struct Game {
    char name[PARTY_SIZE][NAME_LENGTH];
    int occupation;
    int condition[PARTY_SIZE];
    int recovery[PARTY_SIZE]; /* days left until the traveler is well */
    int healthPenalty;        /* applied once on the next daily update */
    int health;               /* higher scores mean worse health */
    int hardship;             /* lingering hunger and exposure */
    int brokenPart;           /* zero or the part number plus one */
    int tongues, wheels, axles;
    int bullets, clothing, food;
    int oxen, sickOx;
    long money; /* cents */
    int pace, rations;
    int year, month, day; /* January is month zero */
    long distance;
    int landmark, route;
    int stopped;
    int weather, temperature;
    long snow, rain; /* accumulated precipitation */
    int rest, delay; /* planned and unplanned days off */
    long lastHunt;   /* distance at last hunt, initially -50 */
};

enum {
    SNOWBOUND,
    BITTEN,
    FOUND_FOOD,
    WILD_FRUIT,
    BLIZZARD_DELAY,
    STORM_DELAY,
    HAILSTORM,
    HEAVY_FOG,
    LOST_TRAIL,
    WRONG_TRAIL,
    IMPASSABLE,
    ROUGH_TRAIL,
    REPAIRED,
    REPLACED,
    STRANDED,
    NO_OXEN,
    SICK_OX,
    FARMER_SAVED_OX,
    DEAD_OX,
    ARM_INJURY,
    LEG_INJURY,
    WANDERING_OX,
    LOST_TRAVELER,
    WAGON_FIRE,
    ABANDONED_WAGON,
    STOLEN_OXEN,
    STOLEN_CLOTHING,
    STOLEN_BULLETS,
    STOLEN_FOOD,
    STOLEN_MONEY,
    NO_GRASS,
    BAD_WATER,
    NO_WATER,
    RECOVERED,
    DOCTOR_SAVED,
    NEW_ILLNESS,
    DEATH
};

/* One journal entry. Quantities are positive for both gains and losses.
   The kind tells the journal which fields apply. */
struct Event {
    int kind;
    int person;
    int detail; /* wagon part or previous illness */
    int food, wheels, axles, tongues, bullets, clothing, oxen;
    long money;
};

int AdvanceDay(struct Game *game, long *lastDay, void *journal, int *mourning, struct GXImage *weather);
int AddJournal(struct Game *game, void *journal, char *text, int style);

#endif
