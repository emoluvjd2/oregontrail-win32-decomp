#ifndef OTWIN_TRAIL_EVENT_DESCRIPTOR_H
#define OTWIN_TRAIL_EVENT_DESCRIPTOR_H

#include "trail_event_context_source.h"

// The Win16 globals retain their names here. Win95 reads both bounds
// from the start of the event tables when resetting a journey.
struct EventRange {
    static const short firstevent, lastevent;
};

typedef char EventSize[sizeof(CRandomEvent) == 42 ? 1 : -1];

#endif
