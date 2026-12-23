#ifndef OTWIN_RNDEVENT_H
#define OTWIN_RNDEVENT_H

#include "trail_event_context_source.h"

// Recovery and drowning notices keep one entry for each traveler.
const int event_party_size = 5;

void initevents();
void cleanupevents();

#endif
