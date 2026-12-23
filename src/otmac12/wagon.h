#ifndef WAGON_H
#define WAGON_H

/* A party carries seven supplies. A wagon takes 110 bytes, with its
   leader's name stored separately in the model's list of slots. */
enum { oxen, clothes, ammunition, wheels, axles, tongues, food, supplyCount };

typedef struct {
    unsigned char wagonFlags, extraFlags, rations, occupation, living, members;
    Str15 names[4];
    short supplies[supplyCount];
    long cents, quantity;
    unsigned char requestedItem, tradeDays;
    unsigned char groupHealth, shortageCarryover, dailyHealthRisk;
    unsigned char healthCondition[5], recoveryDays[5];
    unsigned char recipient;
    short route;
} Record;

/* A slot identifies a player. The value in slots maps it to a wagon
   in records. A value of 255 means that slot has no wagon. */
enum { maxRecords = 32 };

/* These flags describe the whole train. A rest or a delay can run
   while the train is active. A final update tells each player to stop. */
enum {
    trainActive = 1, trainMoving = 2, trainResting = 4, trainDelayed = 8,
    trainCrossing = 16, trainFinished = 32
};

typedef struct {
    unsigned short year;
    unsigned char month, day;
    unsigned char pace, flags, delay, restDays, count, captain;
    unsigned char slots[maxRecords];
    Str15 leaderNames[maxRecords];
    unsigned char depthHalfFeet, widthTensOfFeet;
    unsigned char weatherZone, weather, temperature, unknown559;
    unsigned short totalRain, totalSnow, rain, snow;
    signed char landmark;
    unsigned char milesLeft;
    short totalMiles;
    unsigned char legLength, milesToday, routeChoice, recordCount, slotCount;
    unsigned char startMonth, startDay, ticksPerDay;
    /* These three settings pass from configuration to the saved game.
       Their names give byte offsets where the option labels are unknown. */
    unsigned char option580, option581, option582, huntTimeIndex, allowWagonTalk, pauseSlot;
    unsigned char host;
    short hostRoute;
    Str15 gameName;
    Record records[maxRecords];
} Model;

#endif
