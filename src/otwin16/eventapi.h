#ifndef OTWIN16_EVENTAPI_H
#define OTWIN16_EVENTAPI_H

#include "oregon.h"
#include "gamevars.h"

// NewGame clears each event in this inclusive range. RNDEVENT.CPP
// initializes both bounds alongside its event table.
struct EventRange {
    static int firstevent;
    static int lastevent;
};

void InitGameData();
void CleanupGameData();

#endif
