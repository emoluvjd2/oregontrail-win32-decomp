#ifndef JOURNEY_H
#define JOURNEY_H

#include <Types.h>
#include "wagon.h"
#include "journal.h"

enum { journeyVersion = 2 };

/* The first 40 bytes identify the journey and its location. The
   game writes the message buffer separately after this record. */
typedef struct {
    OSType signature;
    short version;
    Str31 name;
    short landmark;
    Model model;
    JournalState journal;
} SavedJourney;

#endif
