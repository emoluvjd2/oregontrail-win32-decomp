#ifndef CONFIG_H
#define CONFIG_H

#include <Types.h>

enum { singleUser, networkUser, networkLeader };
enum { maxJourneys = 8, maxScores = 10, defaultConfig = 1000 };

/* The 418-byte preferences record is also copied to the local settings.
   The option numbers identify their destinations in the game model.
   Bytes with no established meaning keep their offsets in this record. */
typedef struct {
    Str255 passwordHint;
    unsigned char password[12];
    short network;
    Boolean unknown270;
    unsigned char ticksPerDay, huntTimeIndex;
    unsigned char unknown273[5];
    Boolean journeyEnabled[maxJourneys];
    Str15 journeyNames[maxJourneys];
    unsigned char allowWagonTalk, option580, option581, option582;
} ConfigSettings;

/* Each score pairs a Pascal name with a signed point total. */
typedef struct {
    Str27 name;
    long points;
} ScoreEntry;

typedef struct {
    /* The third word is 26 in both default lists. The game copies it
       when it saves the list but never tests it. */
    short count, capacity, unknown4;
    ScoreEntry entries[maxScores];
} ScoreList;

/* Oregon Config and the CONF resource share this record. The network
   service transfers the settings and individual score lists separately. */
typedef struct {
    OSType signature;
    short version;
    Str31 title;
    ConfigSettings settings;
    ScoreList scores[2];
} Configuration;

#endif
