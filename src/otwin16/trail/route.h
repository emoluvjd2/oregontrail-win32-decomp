#ifndef OTWIN16_ROUTE_H
#define OTWIN16_ROUTE_H

class CLandmark;

// LANDMARK.CPP keeps the current stop. Store, travel and hunting
// read the same record until the party reaches the next landmark.
struct Route {
    static CLandmark *landmark;
};

#endif
