#ifndef OTWIN16_EVENTS_H
#define OTWIN16_EVENTS_H

// The event handler fills this record before notifying the travel
// window. The event dialog writes the player's answer back to it.
struct Events {
    static class CurrentEvent currentevent;
};

#endif
